/* Home Screen Manager - hide PS5 home screen tiles without deleting anything.
 *
 * Launch from Payload Manager. The ELF starts a small web server and opens
 * its menu in the PS5 browser. The same menu is reachable from any phone or
 * PC on the network at http://<PS5-IP>:9797/
 */
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#ifndef HH_HOST
#include <ucontext.h>
#endif
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include <dirent.h>
#include "bigthread.h"
#include "backup.h"
#include <sys/statvfs.h>
#include "texture.h"
#include "icons.h"
#include "datadir.h"
#include "hider.h"
#include "arrange.h"
#include "tabs.h"
#include "custom.h"
#include "sysbg.h"
#include "sysicon.h"
#include "avatar.h"
#include "atrac9.h"
#include "sysmusic.h"
#include "animbg.h"
#include "sysredirect.h"
#include "http.h"
#include "json.h"
#include "launch.h"
#include "platform.h"
#include "strbuf.h"
#include "folder_html.h"
#include "lang_data.h"
#include "notify_text.h"
#include "folders.h"
#include "log.h"
#include "updater.h"
#include "usbpics.h"
#include "font.h"
#include "webui_html.h"

#define HH_PORT 9797

#ifndef HH_DEFAULT_REPO
#define HH_DEFAULT_REPO ""
#endif

static char g_data_dir[256];
static char g_app_db[256];
static char g_state_db[300];
static char g_settings[300];
static char g_backup_dir[300];
static char g_backup_orig[340];
static char g_backup_launch[340];

typedef struct {
  int  open_browser;  /* 1 always open the menu, 0 never, 2 quiet on the first
                         start after boot (Autoload), menu on later starts */
  int  reapply;       /* re-hide tiles the system brought back, at launch */
  int  auto_check;    /* look for updates (GitHub/USB) at launch */
  int  folders_first; /* keep the folders in the first spots of their tab */
  int  show_running;  /* a running game's tile stays on screen (so it can be closed from the row) */
  int  folder_header; /* folder page: show the folder's picture and name at the top */
  int  folder_bar;    /* folder page: show the row with the count and the sort button */
  int  folder_edit;   /* folder page: show the "Edit this folder in Home Screen Manager" link under the games */
  int  theme;         /* 0 dark, 1 light: for the menu and the folder page, on every device */
  int  quiet_start;   /* no "running" notification when Home Screen Manager starts */
  int  hold_refresh;  /* make several changes first: no automatic home screen restarts, a button restarts it by hand */
  int  bulk_raw;      /* test: the bulk background job writes the picture as it is (a JPG), not converted files */
  char repo[128];     /* GitHub "owner/name" for updates */
  int  start_delay;   /* seconds (0 to 10) to wait after start before the start-up notifications */
  char start_msg[121]; /* a message of the user's own, shown after that wait (empty = none) */
  int  start_msg_on;  /* the message is shown at start-up (off by default) */
  int  avatar_every;  /* minutes between two profile picture swaps for users with a list (0 = off) */
  int  music_random;  /* test: at start-up another kept song is written (no restart; the home screen plays it when it loads the file) */
  int  folder_names;  /* folder page, icon view: the game's name under the picture when it is selected */
  char folder_hl[16]; /* folder page: the highlight colour (ps5 = the PS5's own moving gradient, or a colour name) */
  char lang[8];       /* the menu's language: auto (the console's) or a language code */
  char console_lang[8]; /* the console's language: its system setting, or as its browser last said it (Accept-Language) */
} settings_t;

/* only the menu's choices are accepted: off, 5, 10, 15, 30, 60, 90 or 120 minutes */
static int avatar_every_ok(int m) {
  static const int ok[] = {5, 10, 15, 30, 60, 90, 120};
  for (unsigned i = 0; i < sizeof(ok) / sizeof(ok[0]); i++)
    if (m == ok[i]) return m;
  return 0;
}

/* Set when a folder was created or really changed and the home screen should be
 * restarted to show it. The background thread does it (after putting the tile
 * positions right), so two database passes never run at once. */
static volatile int g_hold_pending;   /* changes were made while restarts were held back: the home screen has not shown them yet */
static volatile int g_refresh_request;
static volatile int g_import_running; /* an import is running: folder changes wait */
static volatile int g_refresh_full;  /* a change that needs the home screen restarted (not only redrawn) */
static volatile int g_refresh_watch; /* the refresh follows a deleted folder: log where its tile still is (a look only) */
static volatile int g_refresh_quick; /* the change is done (a bulk run): restart the home screen at once */
static volatile int g_refresh_hold;  /* a refresh is under way: the repair of custom names waits until it is over */
/* restarts the home screen; a font change that has not been seen to work is watched */
static char g_fw_note_path[300];
static char g_fw_now[32];

/* the system software version is kept; when it changed (an update puts the console's own files back) a note stays in the menu until it is dismissed */
static void fw_check(const char *data_dir) {
  char seen_path[300], seen[32] = "";
  snprintf(seen_path, sizeof(seen_path), "%s/fw_seen.txt", data_dir);
  snprintf(g_fw_note_path, sizeof(g_fw_note_path), "%s/fw_note.txt", data_dir);
  if (plat_fw_version(g_fw_now, sizeof(g_fw_now))) g_fw_now[0] = '\0';
  font_set_fw(g_fw_now);
  if (plat_onionhen()) { /* restarting the home screen under OnionHEN can crash the new one (the system recovers by itself); said once */
    hh_log("jailbreak: OnionHEN is running (restarting the home screen can make it crash under OnionHEN)");
    char hp[300];
    snprintf(hp, sizeof(hp), "%s/hen_seen.txt", data_dir);
    if (access(hp, F_OK) != 0) {
      FILE *n = fopen(g_fw_note_path, "a");
      if (n) {
        fputs("OnionHEN is running! Home screen manager depends on refreshing the home screen to see the changes you have made. With OnionHEN running this refresh could result in a crash with a console recovery afterwards. If that happens often please disable OnionHEN only while you are making changes to safely refresh the home screen and enable it again once you are finished. Otherwise there is no conflict between the two programs running alongside.\n", n);
        fclose(n);
      }
      FILE *hf = fopen(hp, "w");
      if (hf) {
        fputs("seen\n", hf);
        fclose(hf);
      }
    }
  }
  if (!g_fw_now[0]) return;
  FILE *f = fopen(seen_path, "r");
  if (f) {
    if (fgets(seen, sizeof(seen), f)) seen[strcspn(seen, "\r\n")] = '\0';
    fclose(f);
  }
  if (seen[0] && strcmp(seen, g_fw_now) != 0) {
    FILE *n = fopen(g_fw_note_path, "a");
    if (n) {
      fputs("The system software has been updated. An update can undo some of the changes you have made. Please reapply them if you want them back.\n", n);
      fclose(n);
    }
    hh_log("system software: changed from %s to %s; files the update replaced are the console's own again", seen, g_fw_now);
  }
  if (strcmp(seen, g_fw_now) != 0) {
    f = fopen(seen_path, "w");
    if (f) {
      fprintf(f, "%s\n", g_fw_now);
      fclose(f);
    }
  }
}

static void fw_note_get(char *out, size_t n) {
  out[0] = '\0';
  FILE *f = fopen(g_fw_note_path, "r");
  if (!f) return;
  size_t k = fread(out, 1, n - 1, f);
  fclose(f);
  out[k] = '\0';
  for (size_t i = 0; i < k; i++)
    if (out[i] == '\n') out[i] = ' ';
  while (k > 0 && out[k - 1] == ' ') out[--k] = '\0';
}

static int shell_restart(void) {
  int old = plat_shellui_pid();
  animbg_planned_restart(font_change_pending() ? 2 : 1);
  int rc = plat_reload_shellui();
  if (rc == 0)
    font_shell_restarted(old);
  else
    animbg_planned_restart(0);
  return rc;
}

static void request_home_refresh(void) {
  g_refresh_full = 1;
  g_refresh_request = 1;
}

static void request_home_refresh_quick(void) {
  g_refresh_quick = 1;
  g_refresh_full = 1;
  g_refresh_request = 1;
}

/* The repository used when none is saved (set at build time; empty = none). An empty value
 * saved in the settings means "use this one". */
static const char *g_default_repo = HH_DEFAULT_REPO;

/* The message in the Start-Up Options field until the user changes or empties it. It is only shown when the user ticks the box. */
#define HH_DEFAULT_START_MSG "\xF0\x9F\x95\xB9\xEF\xB8\x8F All of Your Payloads are Loaded. Time to Start Playing! \xF0\x9F\x8E\xAE"

static long bk_now_ms(void);
/* the highlight colours the folder page knows (the page has the same list) */
static const char *const kHl[] = {"ps5", "white", "gold", "psblue", "blue", "purple", "red", "orange", "green", "teal", "gray"};
static int hl_valid(const char *v) {
  for (size_t i = 0; i < sizeof(kHl) / sizeof(kHl[0]); i++)
    if (!strcmp(v, kHl[i])) return 1;
  return 0;
}

/* the languages the menu, the folder page and the notifications can be in (lists in web/lang/<code>.json) */
static const char *const kLangs[] = {"en", "de", "fr", "es", "pt", "it", "tr"};
static int lang_valid(const char *v) {
  for (size_t i = 0; i < sizeof(kLangs) / sizeof(kLangs[0]); i++)
    if (!strcmp(v, kLangs[i])) return 1;
  return 0;
}
/* the first language of an Accept-Language header that we have ("de-DE,de;q=0.9,en;q=0.8" -> de; pt-BR and pt-PT -> pt) */
static void lang_of_header(const char *h, char *out, size_t n) {
  out[0] = '\0';
  while (h && *h) {
    while (*h == ' ' || *h == ',') h++;
    char c[3] = {0};
    if (isalpha((unsigned char)h[0]) && isalpha((unsigned char)h[1])) {
      c[0] = (char)tolower((unsigned char)h[0]);
      c[1] = (char)tolower((unsigned char)h[1]);
      if (lang_valid(c)) {
        snprintf(out, n, "%s", c);
        return;
      }
    }
    h = strchr(h, ',');
  }
}

static settings_t g_cfg = {1, 1, 1, 0, 1, 1, 1, 1, 0, 0, 0, 0, HH_DEFAULT_REPO, 0, HH_DEFAULT_START_MSG, 0, 0, 0, 1, "ps5", "auto", ""};
static volatile int g_folder_opened; /* set when a folder page is opened (the profile picture timer) */
static pthread_mutex_t g_cover_open_mx = PTHREAD_MUTEX_INITIALIZER;
static char g_cover_open[16]; /* the folder whose page was just opened (its cover, if random games are on) */
static char g_usb_fmt[256];
static char g_github_api[128];
static char g_app_dir[256];
static char g_appmeta_dir[256];
static int  g_folders_fixed = 0;
static int  g_released = 0;
static volatile int g_running = 1;
static int g_reapplied = 0;
static char g_reapplied_ids[256]; /* which tiles that was (title ids) */
static int g_custom_fixed = 0;
static int g_arrange_fixed = 0;

/* ------------------------------------------------------------------------- */
/* paths & settings                                                          */
/* ------------------------------------------------------------------------- */

static char g_data_note[400]; /* what happened to the data folder at start, for the log */

static char g_alive_path[300];
static time_t g_alive_at;
static void alive_touch(void) {
  FILE *f = fopen(g_alive_path, "w");
  g_alive_at = time(NULL);
  if (!f) return;
  fprintf(f, "%lld\n", (long long)g_alive_at);
  fclose(f);
}

/* If the program is ended by a signal it can catch (a crash, or the console asking it to stop), the signal number is
 * written to <data>/lastexit.txt with write() only (nothing else is safe in a handler); the next start logs it.
 * A kill that can't be caught (SIGKILL) leaves nothing, which the running marker below then shows. */
static char g_exit_path[300];
#ifndef HH_HOST
int main(void);
static int put_hex(char *b, int n, const char *label, unsigned long long v) { /* no printf in a signal handler */
  while (*label) b[n++] = *label++;
  b[n++] = '0'; b[n++] = 'x';
  for (int i = 60; i >= 0; i -= 4) b[n++] = "0123456789abcdef"[(v >> i) & 15];
  return n;
}
/* A crash also records where: the instruction that crashed, the address it touched and where main() is, so the
   place in the code can be found with the .elf it came from (main's address makes up for where the loader put it). */
static void exit_signal_handler(int sig, siginfo_t *si, void *uc) {
  char buf[1400];
  int n = 0;
  buf[n++] = 's'; buf[n++] = 'i'; buf[n++] = 'g'; buf[n++] = ' ';
  if (sig >= 10) buf[n++] = (char)('0' + sig / 10);
  buf[n++] = (char)('0' + sig % 10);
  /* On the PS5 the saved CPU state starts 64 bytes into the context, not 16 as the SDK's ucontext_t says (checked
     with the test crash: the crashed instruction is the 29th word, the touched address the 26th). */
  const mcontext_t *mc = uc ? (const mcontext_t *)(const void *)((const char *)uc + 64) : NULL;
  if (sig == SIGSEGV || sig == SIGBUS || sig == SIGILL || sig == SIGFPE) {
    n = put_hex(buf, n, ", at ", mc ? (unsigned long long)mc->mc_rip : 0);
    n = put_hex(buf, n, ", touching ", si ? (unsigned long long)(uintptr_t)si->si_addr : 0);
    n = put_hex(buf, n, ", main at ", (unsigned long long)(uintptr_t)&main);
    if (mc) { /* to check the values above, and for the caller chain below */
      n = put_hex(buf, n, ", stack ", (unsigned long long)mc->mc_rsp);
      n = put_hex(buf, n, ", frame ", (unsigned long long)mc->mc_rbp);
      n = put_hex(buf, n, ", fault ", (unsigned long long)mc->mc_addr);
      n = put_hex(buf, n, ", trap ", (unsigned long long)mc->mc_trapno);
      n = put_hex(buf, n, ", code ", (unsigned long long)mc->mc_err);
    }
  }
  buf[n++] = '\n';
  int fd = open(g_exit_path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
  if (fd >= 0) {
    ssize_t w = write(fd, buf, (size_t)n);
    (void)w;
    /* the saved CPU state as raw numbers: shows where the PS5 really puts each value */
    if (uc && (sig == SIGSEGV || sig == SIGBUS || sig == SIGILL || sig == SIGFPE)) {
      const unsigned long long *cw = (const unsigned long long *)uc;
      n = 0;
      const char *l = "context words:";
      while (*l) buf[n++] = *l++;
      for (int i = 0; i < 64; i++) n = put_hex(buf, n, " ", cw[i]);
      buf[n++] = '\n';
      w = write(fd, buf, (size_t)n);
    }
    /* then the first words on the stack (return addresses show who called): written after the line above, so a
       bad stack can't cost that line */
    if (mc && mc->mc_rsp && (sig == SIGSEGV || sig == SIGBUS || sig == SIGILL || sig == SIGFPE)) {
      const unsigned long long *sp = (const unsigned long long *)(uintptr_t)mc->mc_rsp;
      n = 0;
      const char *l = "stack words:";
      while (*l) buf[n++] = *l++;
      for (int i = 0; i < 24; i++) n = put_hex(buf, n, " ", sp[i]);
      buf[n++] = '\n';
      w = write(fd, buf, (size_t)n);
    }
    close(fd);
  }
  signal(sig, SIG_DFL);
  raise(sig);
}
#endif

static void setup_paths(void) {
  const char *data = "/data/homescreenmanager";
  const char *legacy = "/data/homehider"; /* where the data was before the app was renamed */
  const char *app = "/system_data/priv/mms/app.db";
  const char *usb = "/mnt/usb%d";
  const char *api = "https://api.github.com";
#ifdef HH_HOST
  if (getenv("HH_DATA_DIR")) data = getenv("HH_DATA_DIR");
  legacy = getenv("HH_LEGACY_DATA_DIR"); /* tests only: on a PC nothing is moved unless asked */
  if (getenv("HH_DEFAULT_REPO")) g_default_repo = getenv("HH_DEFAULT_REPO"); /* tests */
  if (getenv("HH_APP_DB")) app = getenv("HH_APP_DB");
  /* test override: must hold exactly one %d and no other conversions */
  if (getenv("HH_USB_FMT")) {
    const char *f = getenv("HH_USB_FMT"), *pc = strchr(f, '%');
    if (pc && pc[1] == 'd' && !strchr(pc + 2, '%') && strlen(f) < sizeof(g_usb_fmt)) usb = f;
    else fprintf(stderr, "HH_USB_FMT ignored: needs one %%d and under %zu characters\n", sizeof(g_usb_fmt));
  }
  if (getenv("HH_GITHUB_API")) api = getenv("HH_GITHUB_API");
#endif
  snprintf(g_usb_fmt, sizeof(g_usb_fmt), "%s", usb);
  snprintf(g_github_api, sizeof(g_github_api), "%s", api);
  const char *appdir = "/user/app";
#ifdef HH_HOST
  if (getenv("HH_USER_APP_DIR")) appdir = getenv("HH_USER_APP_DIR");
#endif
  snprintf(g_app_dir, sizeof(g_app_dir), "%s", appdir);
  const char *appmeta = "/user/appmeta";
#ifdef HH_HOST
  if (getenv("HH_APPMETA_DIR")) appmeta = getenv("HH_APPMETA_DIR");
#endif
  snprintf(g_appmeta_dir, sizeof(g_appmeta_dir), "%s", appmeta);
  /* the data folder was renamed: move the old one over (nothing is lost if that fails) */
  if (legacy && legacy[0] && datadir_move(legacy, data, g_data_note, sizeof(g_data_note)) < 0) data = legacy;
  snprintf(g_cfg.repo, sizeof(g_cfg.repo), "%s", g_default_repo);
  snprintf(g_cfg.start_msg, sizeof(g_cfg.start_msg), "%s", HH_DEFAULT_START_MSG);
  snprintf(g_data_dir, sizeof(g_data_dir), "%s", data);
  snprintf(g_app_db, sizeof(g_app_db), "%s", app);
  snprintf(g_state_db, sizeof(g_state_db), "%s/state.db", g_data_dir);
  snprintf(g_settings, sizeof(g_settings), "%s/settings.txt", g_data_dir);
  snprintf(g_backup_dir, sizeof(g_backup_dir), "%s/backup", g_data_dir);
  snprintf(g_backup_orig, sizeof(g_backup_orig), "%s/app.db.original", g_backup_dir);
  snprintf(g_backup_launch, sizeof(g_backup_launch), "%s/app.db.last-launch", g_backup_dir);
  mkdir(g_data_dir, 0777);
  mkdir(g_backup_dir, 0777);
}

/* The console's language from its system setting (Sony's numbers; checked on a console: 2 French, 4 German, 18 English
 * UK). Every variant uses its language's list; a language without one is English. Returns the number, or -1 when the
 * setting can't be read (then the browser's language is used). Asked at most once a second. */
static int sys_lang(char *out, size_t n) {
  static time_t last;
  static int num = -1;
  time_t now = time(NULL);
  if (now != last) {
    last = now;
    int v;
    num = plat_system_lang(&v) == 0 ? v : -1;
  }
  const char *c = "en";
  switch (num) {
  case -1: return -1;
  case 2: case 22: c = "fr"; break;   /* France, Canada */
  case 3: case 20: c = "es"; break;   /* Spain, Latin America */
  case 4: c = "de"; break;
  case 5: c = "it"; break;
  case 7: case 17: c = "pt"; break;   /* Portugal, Brazil */
  case 19: c = "tr"; break;
  default: break;                     /* English (1 US, 18 UK) and the languages without a list */
  }
  snprintf(out, n, "%s", c);
  return num;
}

/* the notifications on the console use the menu's language: the one chosen, else the console's */
static void nt_update(void) {
  char sl[8];
  if (strcmp(g_cfg.lang, "auto")) nt_set_lang(g_cfg.lang);
  else if (sys_lang(sl, sizeof(sl)) >= 0) nt_set_lang(sl);
  else nt_set_lang(g_cfg.console_lang[0] ? g_cfg.console_lang : "en");
}

static void load_settings(void) {
  FILE *f = fopen(g_settings, "r");
  if (!f) { nt_update(); return; }
  char line[256];
  while (fgets(line, sizeof(line), f)) {
    int v;
    line[strcspn(line, "\r\n")] = '\0';
    if (sscanf(line, "open_browser=%d", &v) == 1) g_cfg.open_browser = v == 2 ? 2 : v ? 1 : 0;
    if (sscanf(line, "reapply=%d", &v) == 1) g_cfg.reapply = v ? 1 : 0;
    if (sscanf(line, "auto_check=%d", &v) == 1) g_cfg.auto_check = v ? 1 : 0;
    if (sscanf(line, "folders_first=%d", &v) == 1) g_cfg.folders_first = v ? 1 : 0;
    if (sscanf(line, "show_running=%d", &v) == 1) g_cfg.show_running = v ? 1 : 0;
    if (sscanf(line, "folder_header=%d", &v) == 1) g_cfg.folder_header = v ? 1 : 0;
    if (sscanf(line, "folder_bar=%d", &v) == 1) g_cfg.folder_bar = v ? 1 : 0;
    if (sscanf(line, "folder_edit=%d", &v) == 1) g_cfg.folder_edit = v ? 1 : 0;
    {
      char hl[16];
      if (sscanf(line, "folder_hl=%15s", hl) == 1 && hl_valid(hl)) snprintf(g_cfg.folder_hl, sizeof(g_cfg.folder_hl), "%s", hl);
    }
    {
      char lg[8];
      if (sscanf(line, "lang=%7s", lg) == 1 && (lang_valid(lg) || !strcmp(lg, "auto"))) snprintf(g_cfg.lang, sizeof(g_cfg.lang), "%s", lg);
      if (sscanf(line, "console_lang=%7s", lg) == 1 && lang_valid(lg)) snprintf(g_cfg.console_lang, sizeof(g_cfg.console_lang), "%s", lg);
    }
    if (sscanf(line, "theme=%d", &v) == 1) g_cfg.theme = v ? 1 : 0;
    if (sscanf(line, "quiet_start=%d", &v) == 1) g_cfg.quiet_start = v ? 1 : 0;
    if (sscanf(line, "start_delay=%d", &v) == 1) g_cfg.start_delay = v < 0 ? 0 : v > 10 ? 10 : v;
    if (sscanf(line, "start_msg_on=%d", &v) == 1) g_cfg.start_msg_on = v ? 1 : 0;
    if (sscanf(line, "avatar_every=%d", &v) == 1) g_cfg.avatar_every = avatar_every_ok(v);
    if (sscanf(line, "music_random=%d", &v) == 1) g_cfg.music_random = v ? 1 : 0;
    if (sscanf(line, "folder_names=%d", &v) == 1) g_cfg.folder_names = v ? 1 : 0;
    if (!strncmp(line, "start_msg=", 10) && strlen(line + 10) < sizeof(g_cfg.start_msg))
      memcpy(g_cfg.start_msg, line + 10, strlen(line + 10) + 1);
    if (sscanf(line, "hold_refresh=%d", &v) == 1) g_cfg.hold_refresh = v ? 1 : 0;
    if (sscanf(line, "bulk_raw=%d", &v) == 1) g_cfg.bulk_raw = v ? 1 : 0;
    if (sscanf(line, "hold_pending=%d", &v) == 1) g_hold_pending = v ? 1 : 0;
    if (!strncmp(line, "repo=", 5) && line[5] && strlen(line + 5) < sizeof(g_cfg.repo) &&
        upd_valid_repo(line + 5)) /* an empty value means "the default" */
      memcpy(g_cfg.repo, line + 5, strlen(line + 5) + 1);
  }
  fclose(f);
  nt_update();
}

static int save_settings(void) {
  nt_update(); /* the language may just have changed */
  char tmp[320];
  snprintf(tmp, sizeof(tmp), "%s.tmp", g_settings);
  FILE *f = fopen(tmp, "w");
  if (!f) return -1;
  fprintf(f, "open_browser=%d\nreapply=%d\nauto_check=%d\nfolders_first=%d\nshow_running=%d\n"
             "folder_header=%d\nfolder_bar=%d\nfolder_edit=%d\ntheme=%d\nquiet_start=%d\nhold_refresh=%d\nhold_pending=%d\nbulk_raw=%d\nrepo=%s\n",
          g_cfg.open_browser, g_cfg.reapply, g_cfg.auto_check, g_cfg.folders_first,
          g_cfg.show_running, g_cfg.folder_header, g_cfg.folder_bar, g_cfg.folder_edit, g_cfg.theme, g_cfg.quiet_start, g_cfg.hold_refresh, g_hold_pending ? 1 : 0, g_cfg.bulk_raw, g_cfg.repo);
  fprintf(f, "start_delay=%d\nstart_msg_on=%d\nstart_msg=%s\navatar_every=%d\nmusic_random=%d\n", g_cfg.start_delay, g_cfg.start_msg_on, g_cfg.start_msg, g_cfg.avatar_every, g_cfg.music_random);
  fprintf(f, "folder_names=%d\n", g_cfg.folder_names);
  fprintf(f, "folder_hl=%s\n", g_cfg.folder_hl);
  fprintf(f, "lang=%s\nconsole_lang=%s\n", g_cfg.lang, g_cfg.console_lang);
  fclose(f);
  return rename(tmp, g_settings);
}

static int file_exists(const char *p) {
  struct stat st;
  return stat(p, &st) == 0;
}

/* ------------------------------------------------------------------------- */
/* request handlers                                                          */
/* ------------------------------------------------------------------------- */

static void send_json(int fd, int status, strbuf_t *sb) {
  if (sb->oom) {
    http_send_text(fd, 500, "application/json", "{\"ok\":false,\"error\":\"out of memory\"}");
    return;
  }
  http_send(fd, status, "application/json", sb->data, sb->len, NULL);
}

static char g_cur_path[256];

static void send_error(int fd, int status, const char *msg) {
  hh_log("HTTP %d on %s: %s", status, g_cur_path, msg);
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":false,\"error\":");
  sb_json_str(&sb, msg);
  sb_puts(&sb, "}");
  send_json(fd, status, &sb);
  sb_free(&sb);
}

static void send_ok(int fd, const char *note) {
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"note\":");
  sb_json_str(&sb, note);
  sb_puts(&sb, "}");
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

static void handle_status(int fd) {
  strbuf_t sb;
  sb_init(&sb);
  char ip[64] = "";
  if (plat_get_ip(ip, sizeof(ip))) ip[0] = '\0';

  hh_t h;
  int ok = hh_open(&h, g_app_db, g_state_db) == 0;

  sb_printf(&sb, "{\"ok\":true,\"version\":\"%s\",\"port\":%d,\"ip\":", HH_VERSION, HH_PORT);
  sb_json_str(&sb, ip);
  sb_printf(&sb, ",\"settings\":{\"open_browser\":%d,\"reapply\":%s,\"auto_check\":%s,"
                 "\"folders_first\":%s,\"show_running\":%s,\"folder_header\":%s,\"folder_bar\":%s,"
                 "\"folder_edit\":%s,\"quiet_start\":%s,\"hold_refresh\":%s,\"hold_pending\":%s,\"bulk_raw\":%s,\"theme\":\"%s\",\"repo\":",
            g_cfg.open_browser, g_cfg.reapply ? "true" : "false",
            g_cfg.auto_check ? "true" : "false", g_cfg.folders_first ? "true" : "false",
            g_cfg.show_running ? "true" : "false", g_cfg.folder_header ? "true" : "false",
            g_cfg.folder_bar ? "true" : "false", g_cfg.folder_edit ? "true" : "false",
            g_cfg.quiet_start ? "true" : "false", g_cfg.hold_refresh ? "true" : "false",
            g_hold_pending ? "true" : "false", g_cfg.bulk_raw ? "true" : "false", g_cfg.theme ? "light" : "dark");
  sb_json_str(&sb, g_cfg.repo);
  sb_printf(&sb, ",\"avatar_every\":%d,\"music_random\":%s", g_cfg.avatar_every, g_cfg.music_random ? "true" : "false");
  sb_printf(&sb, ",\"folder_names\":%s,\"folder_hl\":\"%s\",\"lang\":\"%s\",\"console_lang\":\"%s\"", g_cfg.folder_names ? "true" : "false",
            g_cfg.folder_hl, g_cfg.lang, g_cfg.console_lang);
  sb_printf(&sb, ",\"start_delay\":%d,\"start_msg_on\":%s,\"start_msg\":", g_cfg.start_delay, g_cfg.start_msg_on ? "true" : "false");
  sb_json_str(&sb, g_cfg.start_msg);
  sb_puts(&sb, ",\"default_repo\":");
  sb_json_str(&sb, g_default_repo);
  sb_puts(&sb, "}");
  char who[64] = "";
  if (plat_foreground_user_name(who, sizeof(who))) who[0] = '\0';
  sb_puts(&sb, ",\"user\":");
  sb_json_str(&sb, who);
  sb_printf(&sb, ",\"released_locked\":%d,\"folders_fixed\":%d", g_released,
            g_folders_fixed);
  char fwn[900];
  fw_note_get(fwn, sizeof(fwn));
  sb_puts(&sb, ",\"fw_note\":");
  sb_json_str(&sb, fwn);
  sb_puts(&sb, ",\"marker\":");
  sb_json_str(&sb, upd_marker());
  sb_printf(&sb, ",\"reapplied_at_launch\":%d", g_reapplied);
  sb_printf(&sb, ",\"reapplied_ids\":\"%s\"", g_reapplied_ids); /* title ids only (letters, digits, spaces) */
  sb_printf(&sb, ",\"custom_fixed\":%d", g_custom_fixed);
  sb_printf(&sb, ",\"arrange_fixed\":%d", g_arrange_fixed);
  sb_printf(&sb, ",\"backup\":%s", file_exists(g_backup_orig) ? "true" : "false");
  sb_puts(&sb, ",\"db\":{\"ok\":");
  sb_puts(&sb, ok && h.nusers > 0 ? "true" : "false");
  sb_printf(&sb, ",\"users\":%d,\"error\":", ok ? h.nusers : 0);
  if (!ok) sb_json_str(&sb, h.err);
  else if (h.nusers == 0) sb_json_str(&sb, "Unknown home screen database layout on this firmware.");
  else sb_puts(&sb, "null");
  sb_puts(&sb, "}}");
  if (ok) hh_close(&h);
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

static void handle_list(int fd) {
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    send_error(fd, 500, h.err);
    return;
  }
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"tiles\":");
  if (hh_list(&h, &sb)) {
    send_error(fd, 500, h.err);
  } else {
    sb_puts(&sb, "}");
    send_json(fd, 200, &sb);
  }
  sb_free(&sb);
  hh_close(&h);
}

static void name_of(const char *tid, char *out, size_t n) {
  out[0] = '\0';
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) return;
  hh_title_name(&h, tid, out, n);
  hh_close(&h);
}

/* close_running=1: close the game that is running first (the user said OK)
 * local=1: the page runs in the PS5's own browser (web links open in it) */
/* Opening a folder (or starting a game from one) makes the PS5 write a fresh
 * recency number on the folder's tile. With Keep folders first on, put the
 * folders back in order now rather than at the next background pass, so the
 * home screen reads the right order as early as possible. */
static void front_now(void) {
  if (!g_cfg.folders_first) return;
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db) != 0) return;
  int n = 0;
  folders_front_apply(&h, &n);
  hh_close(&h);
}

static void handle_launch(int fd, const char *query) {
  char tid[32], v[8];
  if (http_query_get(query, "id", tid, sizeof(tid)) || !hh_valid_tid(tid)) {
    send_error(fd, 400, "Missing or invalid title id.");
    return;
  }
  int close_running = !http_query_get(query, "close_running", v, sizeof(v)) && atoi(v);
  int local = !http_query_get(query, "local", v, sizeof(v)) && atoi(v);
  front_now(); /* a game started from a folder page */

  char name[160] = "", url[512] = "";
  int web = 0;
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db) == 0) {
    hh_title_name(&h, tid, name, sizeof(name));
    web = launch_web_url(&h, tid, url, sizeof(url)) == 0;
    hh_close(&h);
  }
  if (!name[0]) snprintf(name, sizeof(name), "%s", tid);

  if (web) {
    hh_log("launch %s: web link %s (%s)", tid, url, local ? "opened in this page" : "opened on the PS5");
    if (!local && plat_launch_browser(url)) {
      send_error(fd, 409, "Couldn't open the PS5 browser.");
      return;
    }
    strbuf_t sb;
    sb_init(&sb);
    sb_puts(&sb, "{\"ok\":true,\"url\":");
    sb_json_str(&sb, url);
    sb_puts(&sb, ",\"note\":");
    char note[240];
    snprintf(note, sizeof(note), local ? "Opening %s" : "Opened %s on the PS5", name);
    sb_json_str(&sb, note);
    sb_puts(&sb, "}");
    send_json(fd, 200, &sb);
    sb_free(&sb);
    return;
  }

  int job = launch_start(tid, name, close_running);
  if (job < 0) {
    send_error(fd, 409, "Still starting the last game. Try again in a moment.");
    return;
  }
  char out[96];
  snprintf(out, sizeof(out), "{\"ok\":true,\"job\":%d}", job);
  http_send_text(fd, 200, "application/json", out);
}

static void handle_launch_status(int fd, const char *query) {
  char v[16] = "";
  http_query_get(query, "job", v, sizeof(v));
  strbuf_t sb;
  sb_init(&sb);
  launch_status_json(atoi(v), &sb, name_of);
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

/* ---- arrange the home screen ---- */

static void handle_arrange(int fd) {
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    send_error(fd, 500, h.err);
    return;
  }
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"arrange\":");
  if (arrange_json(&h, &sb)) send_error(fd, 500, h.err);
  else {
    sb_puts(&sb, "}");
    send_json(fd, 200, &sb);
  }
  sb_free(&sb);
  hh_close(&h);
}

static void handle_arrange_save(int fd, http_req_t *r) {
  unsigned char *body = NULL;
  size_t len = 0;
  if (http_read_body(fd, r, &body, &len, 64 * 1024)) {
    send_error(fd, 400, "Bad request.");
    return;
  }
  char *form = malloc(len + 1);
  if (!form) {
    free(body);
    send_error(fd, 500, "Out of memory.");
    return;
  }
  memcpy(form, body, len);
  form[len] = '\0';
  free(body);
  char *items = malloc(len + 1), *pinned = malloc(len + 1);
  if (!items || !pinned) {
    free(form);
    free(items);
    free(pinned);
    send_error(fd, 500, "Out of memory.");
    return;
  }
  items[0] = pinned[0] = '\0';
  http_query_get(form, "items", items, len + 1);
  http_query_get(form, "pinned", pinned, len + 1);
  free(form);
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    free(items);
    free(pinned);
    send_error(fd, 500, h.err);
    return;
  }
  if (arrange_set(&h, items, pinned)) send_error(fd, 409, h.err);
  else send_ok(fd, "Arrangement saved. The home screen shows it after you open and close any game, or restart.");
  free(items);
  free(pinned);
  hh_close(&h);
}

static void handle_arrange_clear(int fd) {
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    send_error(fd, 500, h.err);
    return;
  }
  if (arrange_clear(&h)) send_error(fd, 409, h.err);
  else send_ok(fd, "Arrangement cleared. The home screen goes back to most-recent order.");
  hh_close(&h);
}

/* ---- move tiles between the Games and Media tabs ---- */

static void handle_tabs_moved(int fd) {
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    send_error(fd, 500, h.err);
    return;
  }
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"moved\":");
  if (tabs_moved_json(&h, &sb)) send_error(fd, 500, h.err);
  else {
    sb_puts(&sb, "}");
    send_json(fd, 200, &sb);
  }
  sb_free(&sb);
  hh_close(&h);
}

static void handle_tab_move(int fd, const char *query) {
  char tid[32], to[16] = "";
  if (http_query_get(query, "id", tid, sizeof(tid)) || !hh_valid_tid(tid)) {
    send_error(fd, 400, "Missing or invalid title id.");
    return;
  }
  http_query_get(query, "to", to, sizeof(to));
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    send_error(fd, 500, h.err);
    return;
  }
  int reset = !strcmp(to, "reset") || !strcmp(to, "original");
  int rc;
  if (folders_is_folder(tid))
    rc = folders_set_tab(&h, tid, to); /* folders have no "original" tab */
  else
    rc = reset ? tabs_reset(&h, tid) : tabs_move(&h, tid, to);
  if (rc) send_error(fd, 409, h.err);
  else send_ok(fd, reset ? "Moved back to its original tab. The home screen shows it after you open and close any game, or restart."
                         : "Moved. The home screen shows it after you open and close any game, or restart.");
  hh_close(&h);
}

/* One of the folder page's own settings for this folder: key = sort, view, perrow, cols_compact, cols_list or hl;
 * value "" = the default folder settings again. Only the folder's record changes, the tile stays as it is. */
static void handle_folder_page(int fd, const char *query) {
  char tid[32] = "", key[16] = "", val[24] = "";
  if (http_query_get(query, "id", tid, sizeof(tid)) || !folders_is_folder(tid)) {
    send_error(fd, 400, "Invalid folder id.");
    return;
  }
  http_query_get(query, "key", key, sizeof(key));
  http_query_get(query, "value", val, sizeof(val));
  if (!folders_page_valid(key, val) || (!strcmp(key, "hl") && val[0] && !hl_valid(val))) {
    send_error(fd, 400, "Unknown folder page setting.");
    return;
  }
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    send_error(fd, 500, h.err);
    return;
  }
  if (folders_page_set(&h, tid, key, val)) send_error(fd, 409, h.err);
  else send_ok(fd, "Saved.");
  hh_close(&h);
}

/* Closing the folder page (idea by strongt1me). A page can't close the PS5 browser, but going to the home screen does.
 * That is used for
 *   - circle: a folder opened with the media hub's Start button from the Game Library left an empty screen when the
 *     browser closed by itself;
 *   - a game started from the folder (game=<title id>): it runs behind the browser, so it is brought to the front.
 * Without the shell's helper library (g_shell_ok 0) the page closes the old way. */
static int g_shell_ok;
static char g_shell_note[200]; /* the shell library's line for the log, from the start */
static int g_leaving;
static int create_big_thread(pthread_t *th, void *(*fn)(void *), void *arg);

static void *folder_leave_worker(void *arg) {
  char *game = arg; /* "" = only to the home screen */
  usleep(200000);   /* the page gets its answer first */
  int rc = plat_go_home();
  if (!game[0] || rc) {
    hh_log("folder page: closed with circle, home screen asked for (0x%08x)", (unsigned)rc);
  } else {
    int open = 1, runs = 0, ms = 0;
    for (; ms < 4000 && (open || !runs); ms += 100) {
      char t[64] = "";
      uint32_t id = 0;
      usleep(100000);
      open = plat_browser_open();
      runs = plat_running_game(t, sizeof(t), &id) == 0 && !strcmp(t, game);
    }
    /* not running (an app that closes itself right away, say): the link would start it a second time */
    if (runs) rc = plat_show_game(game);
    hh_log("folder page: closed for %s after %d ms (browser %s), %s (0x%08x)", game, ms, open ? "still open" : "closed",
           runs ? "game brought to the front" : "game not running, left alone", (unsigned)rc);
  }
  free(game);
  __atomic_store_n(&g_leaving, 0, __ATOMIC_RELEASE);
  return NULL;
}

static void handle_folder_leave(int fd, const char *query) {
  char game[32] = "";
  if (!http_query_get(query, "game", game, sizeof(game)) && !hh_valid_tid(game)) {
    send_error(fd, 400, "Missing or invalid title id.");
    return;
  }
  if (!g_shell_ok) {
    send_error(fd, 501, "The folder can't be closed through the home screen on this console.");
    return;
  }
  if (!__atomic_exchange_n(&g_leaving, 1, __ATOMIC_ACQ_REL)) {
    pthread_t th;
    char *a = strdup(game);
    if (!a || create_big_thread(&th, folder_leave_worker, a) != 0) {
      free(a);
      __atomic_store_n(&g_leaving, 0, __ATOMIC_RELEASE);
      send_error(fd, 500, "Couldn't start the job.");
      return;
    }
    pthread_detach(th);
  }
  send_ok(fd, "ok");
}

static void handle_folder_take_out(int fd, const char *query) {
  if (g_import_running) {
    send_error(fd, 409, "Another long job (an import or a bulk change) is running. Please wait until it has finished.");
    return;
  }
  char tid[32];
  if (http_query_get(query, "id", tid, sizeof(tid)) || !hh_valid_tid(tid)) {
    send_error(fd, 400, "Missing or invalid title id.");
    return;
  }
  char folder[32] = "";
  if (http_query_get(query, "folder", folder, sizeof(folder)) == 0 && folder[0] && !folders_is_folder(folder)) {
    send_error(fd, 400, "Invalid folder id.");
    return;
  }
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    send_error(fd, 500, h.err);
    return;
  }
  if (folders_remove_member(&h, tid, folder)) {
    send_error(fd, 409, h.err);
  } else {
    char left[16] = "";
    folders_of_title(&h, tid, left, sizeof(left));
    send_ok(fd, left[0] ? "Taken out of that folder. It's still in another folder."
                        : "Taken out of the folder. It's back on its tab, and you can move it now.");
  }
  hh_close(&h);
}

/* ---- USB pictures ---- */

/* ---- the system font ---- */

static void handle_fonts_get(int fd) {
  strbuf_t sb;
  sb_init(&sb);
  font_list_json(&sb);
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

static void handle_fonts_usb(int fd) {
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"fonts\":");
  usbpics_list_font_json(&sb);
  sb_puts(&sb, "}");
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

/* the font itself, for the preview in the menu */
static void handle_fonts_file(int fd, const char *query) {
  char id[100] = "";
  const unsigned char *b = NULL;
  size_t l = 0;
  int owned = 0;
  if (http_query_get(query, "id", id, sizeof(id)) || font_load(id, &b, &l, &owned)) {
    http_send_text(fd, 404, "text/plain", "no font");
    return;
  }
  http_send(fd, 200, "font/ttf", b, l, "Cache-Control: max-age=3600\r\n");
  if (owned) free((void *)b);
}

static void handle_fonts_apply(int fd, http_req_t *r, int restore) {
  char id[100] = "", err[400] = "";
  http_query_get(r->query, "id", id, sizeof(id));
  int rc = restore ? font_restore(err, sizeof(err)) : font_apply(id, err, sizeof(err));
  if (rc) {
    send_error(fd, 409, err);
    return;
  }
  request_home_refresh(); /* the home screen reads its fonts when it starts */
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true}");
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

/* a font of the user's own: the request body (?name=<file name>) or a file on the USB drive (?usb=<path>) */
static void handle_fonts_add(int fd, http_req_t *r) {
  char name[100] = "", usb[1024] = "", err[400] = "";
  http_query_get(r->query, "name", name, sizeof(name));
  http_query_get(r->query, "usb", usb, sizeof(usb));
  unsigned char *body = NULL;
  size_t len = 0;
  if (usb[0]) {
    http_drain(fd, r);
    if (usbpics_read_font(usb, &body, &len)) {
      send_error(fd, 404, "That font isn't on the USB drive any more. Plug the drive back in and try again.");
      return;
    }
    if (!name[0]) {
      const char *s = strrchr(usb, '/');
      snprintf(name, sizeof(name), "%s", s ? s + 1 : usb);
    }
  } else {
    int rc = http_read_body(fd, r, &body, &len, FONT_MAX_BYTES);
    if (rc) {
      send_error(fd, rc == -2 ? 413 : 400, "Send a font file (.ttf or .otf, up to 6 MB).");
      return;
    }
  }
  int rc = font_custom_add(name, body, len, err, sizeof(err));
  free(body);
  if (rc) {
    send_error(fd, 409, err);
    return;
  }
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true}");
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

static void handle_fonts_remove(int fd, http_req_t *r) {
  char name[100] = "", err[300] = "";
  http_query_get(r->query, "name", name, sizeof(name));
  if (font_custom_remove(name, err, sizeof(err))) {
    send_error(fd, 409, err);
    return;
  }
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true}");
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

static void handle_usb_images(int fd) {
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"images\":");
  usbpics_list_json(&sb);
  sb_puts(&sb, "}");
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

/* the whole picture, for the crop window (the preview above is only 192 px) */
static void handle_usb_pic(int fd, const char *query) {
  char path[1024];
  unsigned char *buf;
  size_t len;
  if (http_query_get(query, "path", path, sizeof(path)) || usbpics_read(path, &buf, &len)) {
    http_send_text(fd, 404, "text/plain", "no picture");
    return;
  }
  const char *ext = strrchr(path, '.'), *type = "application/octet-stream";
  if (ext) {
    if (!strcasecmp(ext, ".png")) type = "image/png";
    else if (!strcasecmp(ext, ".jpg") || !strcasecmp(ext, ".jpeg")) type = "image/jpeg";
    else if (!strcasecmp(ext, ".gif")) type = "image/gif";
    else if (!strcasecmp(ext, ".bmp")) type = "image/bmp";
  }
  http_send(fd, 200, type, buf, len, "Cache-Control: no-store\r\n");
  free(buf);
}

static void handle_usb_thumb(int fd, const char *query) {
  char path[1024];
  unsigned char *png;
  size_t len;
  if (http_query_get(query, "path", path, sizeof(path)) || usbpics_thumb(path, &png, &len)) {
    http_send_text(fd, 404, "text/plain", "no preview");
    return;
  }
  http_send(fd, 200, "image/png", png, len, "Cache-Control: max-age=3600\r\n");
  free(png);
}

static void handle_hide(int fd, const char *query, int hide) {
  char tid[32];
  if (http_query_get(query, "id", tid, sizeof(tid)) || !hh_valid_tid(tid)) {
    send_error(fd, 400, "Missing or invalid title id.");
    return;
  }
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    send_error(fd, 500, h.err);
    return;
  }
  char folder[16] = "";
  folders_of_title(&h, tid, folder, sizeof(folder));
  if (!hide && folder[0]) {
    send_error(fd, 409, "This game is in a folder. Take it out of its folders to show it again.");
    hh_close(&h);
    return;
  }
  int rc = hide ? hh_hide(&h, tid) : hh_unhide(&h, tid);
  if (rc) send_error(fd, 409, h.err);
  else send_ok(fd, hide ? "hidden" : "shown");
  hh_close(&h);
}

static void handle_unhide_all(int fd) {
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    send_error(fd, 500, h.err);
    return;
  }
  int n = 0;
  if (hh_unhide_all(&h, &n)) send_error(fd, 409, h.err);
  else {
    char note[64];
    snprintf(note, sizeof(note), "%d tile(s) shown again", n);
    send_ok(fd, note);
  }
  hh_close(&h);
}

/* Show a message of the user's own as a console notification right now. */
static void handle_notify_now(int fd, const char *query) {
  char msg[400];
  if (http_query_get(query, "msg", msg, sizeof(msg)) != 0) {
    send_error(fd, 400, "Type a message first.");
    return;
  }
  char clean[sizeof(g_cfg.start_msg)];
  size_t n = 0;
  for (const char *p = msg; *p && n < sizeof(clean) - 1; p++) clean[n++] = ((unsigned char)*p < 32) ? ' ' : *p;
  while (n > 0 && msg[n] && ((unsigned char)msg[n] & 0xC0) == 0x80) n--; /* not in the middle of a character */
  clean[n] = 0;
  while (n > 0 && clean[n - 1] == ' ') clean[--n] = 0;
  size_t s0 = strspn(clean, " ");
  memmove(clean, clean + s0, strlen(clean + s0) + 1);
  if (!clean[0]) {
    send_error(fd, 400, "Type a message first.");
    return;
  }
  plat_notify("%s", clean);
  hh_log("notification: your own message was shown");
  send_ok(fd, "");
}

/* A real change on a folder tile, like the console makes when a folder is opened (lastAccessIndex goes up by one). */
static int bump_folder_access(hh_t *h, const char *tid) {
  int rows = 0;
  for (int i = 0; i < h->nusers; i++) {
    char sql[200];
    snprintf(sql, sizeof(sql), "UPDATE main.\"tbl_iconinfo_%s\" SET lastAccessIndex=lastAccessIndex+1 WHERE titleId=?1", h->users[i]);
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(h->db, sql, -1, &st, NULL) == SQLITE_OK) {
      sqlite3_bind_text(st, 1, tid, -1, SQLITE_STATIC);
      if (sqlite3_step(st) == SQLITE_DONE) rows += sqlite3_changes(h->db);
    }
    if (st) sqlite3_finalize(st);
  }
  return rows;
}

static void handle_settings(int fd, const char *query) {
  char v[16], repo[160];
  if (!http_query_get(query, "repo", repo, sizeof(repo))) {
    /* accept a pasted GitHub URL too */
    char *r = repo;
    if (!strncmp(r, "https://", 8)) r += 8;
    if (!strncmp(r, "github.com/", 11)) r += 11;
    size_t n = strlen(r);
    while (n && (r[n - 1] == '/' || r[n - 1] == ' ')) r[--n] = '\0';
    if (n > 4 && !strcmp(r + n - 4, ".git")) r[n - 4] = '\0';
    if (!upd_valid_repo(r)) {
      send_error(fd, 400, "Use the form owner/name, for example yourname/HomeScreenManager.");
      return;
    }
    if (n) memcpy(g_cfg.repo, r, strlen(r) + 1); /* upd_valid_repo caps it at 100 */
    else snprintf(g_cfg.repo, sizeof(g_cfg.repo), "%s", g_default_repo); /* cleared: back to the default */
    upd_set_repo(g_cfg.repo);
  }
  if (!http_query_get(query, "open_browser", v, sizeof(v)))
    g_cfg.open_browser = atoi(v) == 2 ? 2 : atoi(v) ? 1 : 0;
  if (!http_query_get(query, "reapply", v, sizeof(v))) g_cfg.reapply = atoi(v) ? 1 : 0;
  if (!http_query_get(query, "auto_check", v, sizeof(v))) g_cfg.auto_check = atoi(v) ? 1 : 0;
  if (!http_query_get(query, "show_running", v, sizeof(v))) g_cfg.show_running = atoi(v) ? 1 : 0;
  if (!http_query_get(query, "folder_header", v, sizeof(v))) g_cfg.folder_header = atoi(v) ? 1 : 0;
  if (!http_query_get(query, "folder_bar", v, sizeof(v))) g_cfg.folder_bar = atoi(v) ? 1 : 0;
  if (!http_query_get(query, "folder_edit", v, sizeof(v))) g_cfg.folder_edit = atoi(v) ? 1 : 0;
  if (!http_query_get(query, "folder_names", v, sizeof(v))) g_cfg.folder_names = atoi(v) ? 1 : 0;
  if (!http_query_get(query, "quiet_start", v, sizeof(v))) g_cfg.quiet_start = atoi(v) ? 1 : 0;
  if (!http_query_get(query, "start_delay", v, sizeof(v))) {
    int d = atoi(v);
    g_cfg.start_delay = d < 0 ? 0 : d > 10 ? 10 : d;
  }
  if (!http_query_get(query, "music_random", v, sizeof(v))) g_cfg.music_random = atoi(v) ? 1 : 0;
  if (!http_query_get(query, "avatar_every", v, sizeof(v))) g_cfg.avatar_every = avatar_every_ok(atoi(v));
  if (!http_query_get(query, "start_msg_on", v, sizeof(v))) g_cfg.start_msg_on = atoi(v) ? 1 : 0;
  {
    char msg[400];
    if (!http_query_get(query, "start_msg", msg, sizeof(msg))) {
      /* one line, no control characters, at most 120 bytes (cut on a character boundary) */
      char clean[sizeof(g_cfg.start_msg)];
      size_t n = 0;
      for (const char *p = msg; *p && n < sizeof(clean) - 1; p++) clean[n++] = ((unsigned char)*p < 32) ? ' ' : *p;
      while (n > 0 && msg[n] && ((unsigned char)msg[n] & 0xC0) == 0x80) n--; /* not in the middle of a character */
      clean[n] = 0;
      while (n > 0 && clean[n - 1] == ' ') clean[--n] = 0;
      size_t s0 = strspn(clean, " ");
      memmove(clean, clean + s0, strlen(clean + s0) + 1);
      snprintf(g_cfg.start_msg, sizeof(g_cfg.start_msg), "%s", clean);
    }
  }
  if (!http_query_get(query, "bulk_raw", v, sizeof(v))) {
    int on = atoi(v) ? 1 : 0;
    if (on != g_cfg.bulk_raw) hh_log("bulk wallpapers test: %s", on ? "on, the picture is written as it is (a JPG) for the tiles" : "off, converted files as before");
    g_cfg.bulk_raw = on;
  }
  if (!http_query_get(query, "hold_refresh", v, sizeof(v))) {
    int on = atoi(v) ? 1 : 0;
    if (!on && g_cfg.hold_refresh && g_hold_pending) {
      send_error(fd, 409, "Changes are waiting to be shown. Press Refresh Home Screen Manually first; the switch turns off by itself after that.");
      return;
    }
    if (on != g_cfg.hold_refresh) hh_log("several changes first: %s", on ? "on, the home screen is not restarted until the button is pressed" : "off");
    g_cfg.hold_refresh = on;
    if (!on) g_hold_pending = 0;
  }
  if (!http_query_get(query, "theme", v, sizeof(v))) g_cfg.theme = (!strcmp(v, "light") || atoi(v) == 1) ? 1 : 0;
  if (!http_query_get(query, "folders_first", v, sizeof(v))) {
    int on = atoi(v) ? 1 : 0;
    if (on != g_cfg.folders_first) {
      g_cfg.folders_first = on; /* first, so the background check follows */
      hh_t h;
      if (hh_open(&h, g_app_db, g_state_db) == 0) {
        int n = 0;
        if (on) folders_front_apply(&h, &n);
        else folders_front_clear(&h);
        hh_log("folders first: %s (%d row(s) set)", on ? "on" : "off", n);
        hh_close(&h);
      }
    }
  }
  if (!http_query_get(query, "lang", v, sizeof(v))) {
    if (!lang_valid(v) && strcmp(v, "auto")) {
      send_error(fd, 400, "Unknown language.");
      return;
    }
    memcpy(g_cfg.lang, v, strlen(v) + 1); /* a known code or "auto": always short */
  }
  if (!http_query_get(query, "folder_hl", v, sizeof(v))) {
    if (!hl_valid(v)) {
      send_error(fd, 400, "Unknown highlight colour.");
      return;
    }
    snprintf(g_cfg.folder_hl, sizeof(g_cfg.folder_hl), "%s", v);
  }
  if (save_settings()) send_error(fd, 500, "Could not save settings.");
  else send_ok(fd, "saved");
}

/* The log by itself, as plain text (the same lines that end the diagnostics). */
static void handle_log(int fd, const char *query) {
  strbuf_t sb;
  sb_init(&sb);
  hh_log_tail(&sb, 600000);
  int dl = query && strstr(query, "download"); /* the menu's "Download the log" button: save it as a text file */
  if (sb.oom) http_send_text(fd, 500, "text/plain", "out of memory");
  else http_send(fd, 200, "text/plain; charset=utf-8", sb.data, sb.len,
                 dl ? "Cache-Control: no-store\r\nContent-Disposition: attachment; filename=\"HomeScreenManager_log.txt\"\r\n"
                    : "Cache-Control: no-store\r\n");
  sb_free(&sb);
}

static void handle_diag(int fd) {
  strbuf_t sb;
  sb_init(&sb);
  hh_t h;
  int ok = hh_open(&h, g_app_db, g_state_db) == 0;
  hh_diag(&h, &sb);
  if (ok) hh_close(&h);
  sb_printf(&sb, "\nBackups: original=%s last-launch=%s\n",
            file_exists(g_backup_orig) ? "yes" : "no",
            file_exists(g_backup_launch) ? "yes" : "no");
  sb_puts(&sb, "\n== Log (newest last) ==\n");
  hh_log_tail(&sb, 12000);
  if (sb.oom) http_send_text(fd, 500, "text/plain", "out of memory");
  else http_send(fd, 200, "text/plain; charset=utf-8", sb.data, sb.len, NULL);
  sb_free(&sb);
}

static int send_file(int fd, const char *path, const char *ctype, const char *extra) {
  FILE *f = fopen(path, "rb");
  if (!f) return -1;
  fseek(f, 0, SEEK_END);
  long sz = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (sz <= 0 || sz > 64L * 1024 * 1024) {
    fclose(f);
    return -1;
  }
  char *buf = malloc((size_t)sz);
  if (!buf) {
    fclose(f);
    return -1;
  }
  size_t got = fread(buf, 1, (size_t)sz, f);
  fclose(f);
  if (got != (size_t)sz) {
    free(buf);
    return -1;
  }
  http_send(fd, 200, ctype, buf, got, extra);
  free(buf);
  return 0;
}

static void handle_icon(int fd, const char *query) {
  char tid[32], path[512];
  if (http_query_get(query, "id", tid, sizeof(tid)) || !hh_valid_tid(tid)) {
    http_send_text(fd, 404, "text/plain", "no icon");
    return;
  }
  if (sysicon_available(tid) && sysicon_path(tid, path, sizeof(path)) == 0 &&
      send_file(fd, path, "image/png", "Cache-Control: no-cache\r\n") == 0)
    return;
  hh_t h;
  int ok = hh_open(&h, g_app_db, g_state_db) == 0;
  if (!ok) h.db = NULL;
  int found = hh_icon_path(&h, tid, path, sizeof(path)) == 0;
  if (ok) hh_close(&h);
  if (found) {
    const char *dot = strrchr(path, '.');
    const char *ctype = (dot && (!strcasecmp(dot, ".jpg") || !strcasecmp(dot, ".jpeg")))
                            ? "image/jpeg" : "image/png";
    if (send_file(fd, path, ctype, "Cache-Control: max-age=3600\r\n") == 0) return;
  }
  http_send_text(fd, 404, "text/plain", "no icon");
}

static void handle_backup_download(int fd) {
  if (send_file(fd, g_backup_orig, "application/octet-stream",
                "Content-Disposition: attachment; filename=\"app.db.original\"\r\n"))
    http_send_text(fd, 404, "text/plain", "No backup yet.");
}

static void handle_restore(int fd) {
  char err[256] = "";
  if (!file_exists(g_backup_orig)) {
    send_error(fd, 404, "No original backup found.");
    return;
  }
  /* keep a copy of the current state before overwriting it */
  char before[360];
  snprintf(before, sizeof(before), "%s/app.db.before-restore", g_backup_dir);
  hh_copy_db(g_app_db, before, err, sizeof(err));
  folders_hold(1); /* the repair of folder tiles must not run between the copy and the reset */
  {
    hh_t h;
    if (hh_open(&h, g_app_db, g_state_db) == 0) {
      folders_remove_all_tiles(&h); /* the original database has no folders */
      custom_forget_all(&h);        /* ...and the original names and pictures */
      hh_close(&h);
    }
  }
  if (hh_copy_db(g_backup_orig, g_app_db, err, sizeof(err))) {
    folders_hold(0);
    send_error(fd, 500, err);
    return;
  }
  hh_reset_state(g_state_db, err, sizeof(err));
  folders_hold(0);
  send_ok(fd, "Original database restored. Restart the PS5 to finish.");
}

/* The launcher app asks HSM to open its menu after the app itself has closed: a browser started by an app
 * that then exits is closed with it. The menu is opened a moment later from here. */
static void *open_menu_worker(void *arg) {
  long delay_ms = (long)(intptr_t)arg;
  usleep((useconds_t)(delay_ms * 1000));
  char url[64];
  snprintf(url, sizeof(url), "http://127.0.0.1:%d/", HH_PORT);
  if (plat_launch_browser(url)) hh_log("open menu: couldn't open the browser");
  else hh_log("open menu: the menu was opened (asked by the launcher app)");
  return NULL;
}

static void handle_open_menu(int fd, const char *query) {
  char v[16];
  long delay = 2000;
  if (http_query_get(query, "delay", v, sizeof(v))) {
    delay = atol(v);
    if (delay < 0) delay = 0;
    if (delay > 10000) delay = 10000;
  }
  pthread_t t;
  if (hh_thread(&t, open_menu_worker, (void *)(intptr_t)delay, HH_STACK_MID) != 0) {
    send_error(fd, 500, "Could not start the menu opener.");
    return;
  }
  pthread_detach(t);
  send_ok(fd, "Menu will open");
}

static void handle_reload(int fd, const char *query) {
  (void)query;
  if (shell_restart()) {
    send_error(fd, 500, "Could not find the home screen process.");
    return;
  }
  if (g_cfg.hold_refresh) { /* several changes first: the restart by hand ends it, the switch goes off again */
    g_cfg.hold_refresh = 0;
    g_hold_pending = 0;
    save_settings();
    hh_log("several changes first: the home screen was restarted by hand, the switch is off again");
  }
  send_ok(fd, "Home screen restarting");
}

static void handle_update_status(int fd) {
  strbuf_t sb;
  sb_init(&sb);
  upd_status_json(&sb);
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

static void handle_update_check(int fd) {
  if (upd_start_check(0)) send_error(fd, 409, "An update check is already running.");
  else send_ok(fd, "checking");
}

/* ---- folders ---- */

static void handle_folders(int fd) {
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    send_error(fd, 500, h.err);
    return;
  }
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"folders\":");
  if (folders_list_json(&h, &sb)) send_error(fd, 500, h.err);
  else {
    sb_puts(&sb, "}");
    send_json(fd, 200, &sb);
  }
  sb_free(&sb);
  hh_close(&h);
}

static void handle_folder(int fd, const char *query) {
  char id[32];
  hh_t h;
  if (http_query_get(query, "id", id, sizeof(id))) id[0] = '\0';
  if (hh_open(&h, g_app_db, g_state_db)) {
    send_error(fd, 500, h.err);
    return;
  }
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"folder\":");
  if (folders_get_json(&h, id, &sb)) send_error(fd, 404, h.err);
  else {
    /* how the folder page is laid out (the page is one fixed file) */
    sb_printf(&sb, ",\"page\":{\"header\":%s,\"bar\":%s,\"edit\":%s,\"names\":%s,\"hl\":\"%s\",\"shell\":%s}}", g_cfg.folder_header ? "true" : "false",
              g_cfg.folder_bar ? "true" : "false", g_cfg.folder_edit ? "true" : "false",
              g_cfg.folder_names ? "true" : "false", g_cfg.folder_hl, g_shell_ok ? "true" : "false");
    send_json(fd, 200, &sb);
  }
  sb_free(&sb);
  hh_close(&h);
}

/* ---- saving a folder in the background ----
 * Adding a folder's tile goes through the console's installer, which takes about
 * 90 seconds on newer firmware. With ?async=1 the save runs on its own thread and
 * the answer comes at once ({"job":N}); the menu then asks /api/folders/job until
 * it is done. Without it the save is answered when it has finished, as before. */
static void sb_error_json(strbuf_t *sb, const char *msg) {
  sb_puts(sb, "{\"ok\":false,\"error\":");
  sb_json_str(sb, msg);
  sb_puts(sb, "}");
}

/* the answer for a folder that was saved (the same for both ways of asking) */
static void sb_saved_json(strbuf_t *sb, hh_t *h, const char *out_id, const char *note, int changed) {
  sb_printf(sb, "{\"ok\":true,\"id\":\"%s\",\"changed\":%s,\"note\":", out_id, changed ? "true" : "false");
  sb_json_str(sb, note[0] ? note : NULL);
  sb_puts(sb, ",\"folder\":");
  folders_get_json(h, out_id, sb);
  sb_puts(sb, "}");
}

typedef struct {
  char id[32], name[256], tab[16], color[16];
  int  style;
  char *items;
  int  later;    /* only write the files: a following request (picture, background) installs the tile */
  int  cover_on, cover_color, cover_style, cover_every; /* random games / colour / layout on the cover (-1: not sent, keep) and the timer */
  int  refresh;  /* restart the home screen when this is done (if anything changed) */
} fjob_args_t;

static struct {
  pthread_mutex_t mx;
  int  last;     /* number of the latest job */
  int  running;
  int  done;
  char *result;  /* the JSON answer of the latest job */
} FJ = {PTHREAD_MUTEX_INITIALIZER, 0, 0, 0, NULL};

/* The folder cover settings sent with a save. An existing folder gets them before the save, so its drawing already
 * uses them; a new one after (its id is known then). If only they changed, the cover is drawn again here and the save
 * counts as a change (without a home screen restart: the picture is put into the database directly). */
static int cover_before(hh_t *h, const char *id, int on, int rcolor, int rstyle, int every) {
  int c = 0;
  if (on >= 0 && id[0]) folders_cover_set(h, id, on, rcolor > 0, rstyle > 0, every, &c);
  return c;
}
static void cover_after(hh_t *h, const char *id_sent, const char *out_id, int on, int rcolor, int rstyle, int every, int before, int *changed) {
  int c = before;
  if (on >= 0 && !id_sent[0]) folders_cover_set(h, out_id, on, rcolor > 0, rstyle > 0, every, &c);
  if (c && (!*changed || !id_sent[0])) {
    if (folders_cover_redraw(h, out_id) == 0 || !*changed) *changed = 1;
  }
}

static int create_big_thread(pthread_t *th, void *(*fn)(void *), void *arg);

static void *folder_job_worker(void *arg) {
  fjob_args_t *a = arg;
  strbuf_t sb;
  sb_init(&sb);
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    sb_error_json(&sb, h.err);
  } else {
    char out_id[16] = "", note[200] = "";
    int changed = 1;
    int cb = cover_before(&h, a->id, a->cover_on, a->cover_color, a->cover_style, a->cover_every);
    if (a->later) folders_defer_install(1);
    int save_bad = folders_save(&h, a->id, a->name, a->tab, a->color, a->style, a->items, out_id, note, sizeof(note), &changed);
    if (a->later) folders_forget_pending();
    if (save_bad) {
      hh_log("folder job: not saved: %s", h.err);
      sb_error_json(&sb, h.err);
    } else {
      int saved_changed = changed; /* the home screen restart only for the folder itself, never for the cover alone */
      cover_after(&h, a->id, out_id, a->cover_on, a->cover_color, a->cover_style, a->cover_every, cb, &changed);
      sb_saved_json(&sb, &h, out_id, note, changed);
      int soft_ok = folders_take_soft_ok();
      if (a->refresh && saved_changed && !soft_ok) request_home_refresh();
    }
    hh_close(&h);
  }
  char *res = NULL;
  if (!sb.oom && sb.data) {
    res = malloc(sb.len + 1);
    if (res) {
      memcpy(res, sb.data, sb.len);
      res[sb.len] = '\0';
    }
  }
  if (!res) res = strdup("{\"ok\":false,\"error\":\"Out of memory.\"}");
  sb_free(&sb);
  pthread_mutex_lock(&FJ.mx);
  free(FJ.result);
  FJ.result = res;
  FJ.running = 0;
  FJ.done = 1;
  pthread_mutex_unlock(&FJ.mx);
  free(a->items);
  free(a);
  return NULL;
}

/* job number, -1 if another folder change is still running, -2 if out of memory */
static int folder_job_start(const char *id, const char *name, const char *tab, const char *color, int style,
                            const char *items, int refresh, int later, int cover_on, int cover_color, int cover_style, int cover_every) {
  pthread_mutex_lock(&FJ.mx);
  if (FJ.running) {
    pthread_mutex_unlock(&FJ.mx);
    return -1;
  }
  fjob_args_t *a = calloc(1, sizeof(*a));
  if (a) a->items = strdup(items);
  if (!a || !a->items) {
    if (a) free(a->items);
    free(a);
    pthread_mutex_unlock(&FJ.mx);
    return -2;
  }
  snprintf(a->id, sizeof(a->id), "%s", id);
  snprintf(a->name, sizeof(a->name), "%s", name);
  snprintf(a->tab, sizeof(a->tab), "%s", tab);
  snprintf(a->color, sizeof(a->color), "%s", color);
  a->style = style;
  a->refresh = refresh;
  a->later = later;
  a->cover_on = cover_on;
  a->cover_color = cover_color;
  a->cover_style = cover_style;
  a->cover_every = cover_every;
  pthread_t t;
  if (create_big_thread(&t, folder_job_worker, a) != 0) { /* a folder's tile is drawn there: big layout tables */
    free(a->items);
    free(a);
    pthread_mutex_unlock(&FJ.mx);
    return -2;
  }
  pthread_detach(t);
  FJ.last++;
  FJ.running = 1;
  FJ.done = 0;
  free(FJ.result);
  FJ.result = NULL;
  int job = FJ.last;
  pthread_mutex_unlock(&FJ.mx);
  return job;
}

static void handle_folder_job(int fd, const char *query) {
  char v[16] = "";
  http_query_get(query, "job", v, sizeof(v));
  int job = atoi(v);
  strbuf_t sb;
  sb_init(&sb);
  int code = 200;
  pthread_mutex_lock(&FJ.mx);
  if (job <= 0 || job != FJ.last) {
    code = 404;
    sb_error_json(&sb, "Unknown folder job.");
  } else if (FJ.running || !FJ.done) {
    sb_puts(&sb, "{\"ok\":true,\"done\":false}");
  } else {
    sb_puts(&sb, "{\"ok\":true,\"done\":true,\"result\":");
    sb_puts(&sb, FJ.result ? FJ.result : "{\"ok\":false,\"error\":\"No result.\"}");
    sb_puts(&sb, "}");
  }
  pthread_mutex_unlock(&FJ.mx);
  send_json(fd, code, &sb);
  sb_free(&sb);
}

static void handle_folder_save(int fd, http_req_t *r) {
  if (g_import_running) {
    http_drain(fd, r);
    send_error(fd, 409, "Another long job (an import or a bulk change) is running. Please wait until it has finished.");
    return;
  }
  unsigned char *body = NULL;
  size_t len = 0;
  if (http_read_body(fd, r, &body, &len, 64 * 1024)) {
    send_error(fd, 400, "Bad request.");
    return;
  }
  char *form = malloc(len + 1);
  if (!form) {
    free(body);
    send_error(fd, 500, "Out of memory.");
    return;
  }
  memcpy(form, body, len);
  form[len] = '\0';
  free(body);

  char id[32] = "", name[256] = "", tab[16] = "games", color[16] = "blue";
  char *items = malloc(len + 1);
  if (!items) {
    free(form);
    send_error(fd, 500, "Out of memory.");
    return;
  }
  items[0] = '\0';
  http_query_get(form, "id", id, sizeof(id));
  http_query_get(form, "name", name, sizeof(name));
  http_query_get(form, "tab", tab, sizeof(tab));
  http_query_get(form, "color", color, sizeof(color));
  char sv[8] = "";
  int style = !http_query_get(form, "style", sv, sizeof(sv)) ? atoi(sv) : -1; /* none sent: keep the present one */
  http_query_get(form, "items", items, len + 1);
  char cov[8] = "", cev[8] = "", ccl[8] = "", cst[8] = "";
  int cover_on = !http_query_get(form, "cover_on", cov, sizeof(cov)) ? atoi(cov) != 0 : -1; /* not sent: keep */
  int cover_color = !http_query_get(form, "cover_color", ccl, sizeof(ccl)) ? atoi(ccl) != 0 : 0;
  int cover_style = !http_query_get(form, "cover_style", cst, sizeof(cst)) ? atoi(cst) != 0 : 0;
  int cover_every = !http_query_get(form, "cover_every", cev, sizeof(cev)) ? atoi(cev) : 0;
  free(form);

  char av[8] = "", rv[8] = "";
  int refresh = !http_query_get(r->query, "refresh", rv, sizeof(rv)) && atoi(rv);
  char lv[8] = "";
  int later = !http_query_get(r->query, "later", lv, sizeof(lv)) && atoi(lv);
  if (!http_query_get(r->query, "async", av, sizeof(av)) && atoi(av)) {
    int job = folder_job_start(id, name, tab, color, style, items, refresh, later, cover_on, cover_color, cover_style, cover_every);
    free(items);
    if (job == -1) {
      send_error(fd, 409, "Another folder change is still being made. Please wait until it has finished.");
    } else if (job < 0) {
      send_error(fd, 500, "Out of memory.");
    } else {
      strbuf_t sb;
      sb_init(&sb);
      sb_printf(&sb, "{\"ok\":true,\"job\":%d,\"id\":", job);
      sb_json_str(&sb, id);
      sb_puts(&sb, "}");
      send_json(fd, 200, &sb);
      sb_free(&sb);
    }
    return;
  }

  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    free(items);
    send_error(fd, 500, h.err);
    return;
  }
  char out_id[16] = "", note[200] = "";
  int changed = 1;
  int cb = cover_before(&h, id, cover_on, cover_color, cover_style, cover_every);
  if (later) folders_defer_install(1);
  int save_bad = folders_save(&h, id, name, tab, color, style, items, out_id, note, sizeof(note), &changed);
  if (later) folders_forget_pending();
  if (save_bad) {
    send_error(fd, 409, h.err);
  } else {
    int saved_changed = changed;
    cover_after(&h, id, out_id, cover_on, cover_color, cover_style, cover_every, cb, &changed);
    strbuf_t sb;
    sb_init(&sb);
    sb_saved_json(&sb, &h, out_id, note, changed);
    send_json(fd, 200, &sb);
    sb_free(&sb);
    int soft_ok = folders_take_soft_ok();
    if (refresh && saved_changed && !soft_ok) request_home_refresh();
  }
  free(items);
  hh_close(&h);
}

static void handle_folder_delete(int fd, const char *query) {
  if (g_import_running) {
    send_error(fd, 409, "Another long job (an import or a bulk change) is running. Please wait until it has finished.");
    return;
  }
  char id[32] = "";
  http_query_get(query, "id", id, sizeof(id));
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    send_error(fd, 500, h.err);
    return;
  }
  if (folders_delete(&h, id)) send_error(fd, 409, h.err);
  else {
    send_ok(fd, "Folder removed. Its games are back on the home screen.");
  }
  hh_close(&h);
}

static void handle_folder_icon_set(int fd, http_req_t *r) {
  if (g_import_running) {
    http_drain(fd, r);
    send_error(fd, 409, "Another long job (an import or a bulk change) is running. Please wait until it has finished.");
    return;
  }
  char id[32] = "", v[8];
  http_query_get(r->query, "id", id, sizeof(id));
  int reset = !http_query_get(r->query, "reset", v, sizeof(v)) && atoi(v);
  char usb[1024] = "";
  http_query_get(r->query, "usb", usb, sizeof(usb));
  unsigned char *body = NULL;
  size_t len = 0;
  if (usb[0]) {
    http_drain(fd, r);
    if (usbpics_read(usb, &body, &len)) {
      send_error(fd, 404, "That picture isn't on the USB drive any more. Plug the drive back in and try again.");
      return;
    }
  } else if (!reset) {
    int rc = http_read_body(fd, r, &body, &len, USBPIC_MAX_BYTES);
    if (rc) {
      send_error(fd, rc == -2 ? 413 : 400, "Send a PNG, JPG, BMP, GIF or TGA picture (up to 32 MB).");
      return;
    }
  } else {
    http_drain(fd, r);
  }
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    free(body);
    send_error(fd, 500, h.err);
    return;
  }
  char rv[8] = "";
  int want_refresh = !http_query_get(r->query, "refresh", rv, sizeof(rv)) && atoi(rv);
  char lv[8] = "";
  int later = !http_query_get(r->query, "later", lv, sizeof(lv)) && atoi(lv);
  if (later) folders_defer_install(1);
  int existed = want_refresh && !later && folders_has_tile(&h, id);
  int icon_bad = folders_set_icon(&h, id, reset ? NULL : body, len);
  if (later) folders_forget_pending();
  if (icon_bad) {
    send_error(fd, 409, h.err);
  } else {
    send_ok(fd, reset ? "Back to the automatic icon." : "Folder picture updated.");
    if (want_refresh && !(existed ? folders_soft_install(&h, id) : folders_has_tile(&h, id))) request_home_refresh(); /* a new tile was installed by the step itself */
  }
  free(body);
  hh_close(&h);
}

/* ---- names and pictures of any tile ---- */

static void handle_custom_get(int fd, const char *query) {
  char id[32] = "";
  http_query_get(query, "id", id, sizeof(id));
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    send_error(fd, 500, h.err);
    return;
  }
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"item\":");
  if (custom_get_json(&h, id, &sb)) send_error(fd, 400, h.err);
  else {
    sb_puts(&sb, "}");
    send_json(fd, 200, &sb);
  }
  sb_free(&sb);
  hh_close(&h);
}

static void handle_custom_name(int fd, http_req_t *r) {
  char id[32] = "", v[8], name[400] = "";
  http_query_get(r->query, "id", id, sizeof(id));
  int reset = !http_query_get(r->query, "reset", v, sizeof(v)) && atoi(v);
  unsigned char *body = NULL;
  size_t len = 0;
  if (reset || r->content_length <= 0) {
    http_drain(fd, r);
  } else if (http_read_body(fd, r, &body, &len, 8 * 1024)) {
    send_error(fd, 400, "Bad request.");
    return;
  }
  if (!reset && body) {
    char *form = malloc(len + 1);
    if (form) {
      memcpy(form, body, len);
      form[len] = '\0';
      http_query_get(form, "name", name, sizeof(name));
      free(form);
    }
  }
  free(body);
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    send_error(fd, 500, h.err);
    return;
  }
  if (custom_set_name(&h, id, reset ? NULL : name)) send_error(fd, 409, h.err);
  else send_ok(fd, reset || !name[0] ? "Original name back." : "Name saved.");
  hh_close(&h);
}

/* Picture for a POST: ?usb=<path>, the request body, or nothing (?reset=1).
 * Returns 0 and *body (malloc'd, NULL for reset); on error the reply is sent. */
static int read_picture(int fd, http_req_t *r, int reset, unsigned char **body, size_t *len) {
  char usb[1024] = "";
  *body = NULL;
  *len = 0;
  http_query_get(r->query, "usb", usb, sizeof(usb));
  if (usb[0]) {
    http_drain(fd, r);
    if (usbpics_read(usb, body, len)) {
      send_error(fd, 404, "That picture isn't on the USB drive any more. Plug the drive back in and try again.");
      return -1;
    }
  } else if (!reset) {
    int rc = http_read_body(fd, r, body, len, USBPIC_MAX_BYTES);
    if (rc) {
      send_error(fd, rc == -2 ? 413 : 400, "Send a PNG, JPG, BMP, GIF or TGA picture (up to 32 MB).");
      return -1;
    }
  } else {
    http_drain(fd, r);
  }
  return 0;
}

static void handle_custom_bg(int fd, http_req_t *r) {
  char id[32] = "", v[8];
  http_query_get(r->query, "id", id, sizeof(id));
  int reset = !http_query_get(r->query, "reset", v, sizeof(v)) && atoi(v);
  unsigned char *body;
  size_t len;
  if (read_picture(fd, r, reset, &body, &len)) return;
  if (sysbg_is(id)) { /* a system tile: its background is a file of the console's, not a database entry */
    char err[300] = "";
    int rc;
    if (reset) rc = sysbg_reset(id, err, sizeof(err)); /* then any database entry of an older build goes below */
    else {
      sysbg_blob_t blob;
      rc = sysbg_prepare(body, len, &blob, err, sizeof(err));
      if (rc == 0) {
        rc = sysbg_write(id, &blob, err, sizeof(err));
        sysbg_blob_free(&blob);
      }
    }
    if (rc) {
      send_error(fd, 409, err);
      free(body);
      return;
    }
    if (!reset) {
      send_ok(fd, "Background saved.");
      free(body);
      return;
    }
  }
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    free(body);
    send_error(fd, 500, h.err);
    return;
  }
  char sm[8] = "";
  http_query_get(r->query, "small", sm, sizeof(sm));
  custom_set_small(reset ? 0 : atoi(sm));
  int brc = custom_set_bg(&h, id, reset ? NULL : body, len);
  custom_set_small(0);
  if (brc) send_error(fd, 409, h.err);
  else send_ok(fd, reset ? "Original background back." : "Background saved.");
  free(body);
  hh_close(&h);
}

static void send_jpg_or_404(int fd, int found, const char *path) {
  if (!found || send_file(fd, path, "image/jpeg", "Cache-Control: no-cache\r\n"))
    http_send_text(fd, 404, "text/plain", "no background");
}

static void handle_custom_bg_get(int fd, const char *query) {
  char id[32] = "", path[400];
  http_query_get(query, "id", id, sizeof(id));
  if (sysbg_is(id)) {
    send_jpg_or_404(fd, sysbg_preview_path(id, path, sizeof(path)) == 0, path);
    return;
  }
  hh_t h;
  int found = 0;
  if (hh_open(&h, g_app_db, g_state_db) == 0) {
    found = custom_bg_path(&h, id, path, sizeof(path)) == 0;
    hh_close(&h);
  }
  send_jpg_or_404(fd, found, path);
}

static void handle_folder_bg_set(int fd, http_req_t *r) {
  if (g_import_running) {
    http_drain(fd, r);
    send_error(fd, 409, "Another long job (an import or a bulk change) is running. Please wait until it has finished.");
    return;
  }
  char id[32] = "", v[8];
  http_query_get(r->query, "id", id, sizeof(id));
  int reset = !http_query_get(r->query, "reset", v, sizeof(v)) && atoi(v);
  unsigned char *body;
  size_t len;
  if (read_picture(fd, r, reset, &body, &len)) return;
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    free(body);
    send_error(fd, 500, h.err);
    return;
  }
  char rv[8] = "";
  int want_refresh = !http_query_get(r->query, "refresh", rv, sizeof(rv)) && atoi(rv);
  char lv[8] = "";
  int later = !http_query_get(r->query, "later", lv, sizeof(lv)) && atoi(lv);
  if (later) folders_defer_install(1);
  int existed = want_refresh && !later && folders_has_tile(&h, id);
  int bg_bad = folders_set_bg(&h, id, reset ? NULL : body, len);
  if (later) folders_forget_pending();
  if (bg_bad) {
    send_error(fd, 409, h.err);
  } else {
    send_ok(fd, reset ? "Background removed." : "Background saved.");
    if (want_refresh && !(existed ? folders_soft_install(&h, id) : folders_has_tile(&h, id))) request_home_refresh(); /* a new tile was installed by the step itself */
  }
  free(body);
  hh_close(&h);
}

static void handle_folder_bg_get(int fd, const char *query) {
  char id[32] = "", path[400];
  http_query_get(query, "id", id, sizeof(id));
  send_jpg_or_404(fd, folders_bg_path(id, path, sizeof(path)) == 0, path);
}

static void handle_custom_icon(int fd, http_req_t *r) {
  char id[32] = "", v[8], usb[1024] = "";
  http_query_get(r->query, "id", id, sizeof(id));
  int reset = !http_query_get(r->query, "reset", v, sizeof(v)) && atoi(v);
  int clear = !http_query_get(r->query, "clear", v, sizeof(v)) && atoi(v);
  http_query_get(r->query, "usb", usb, sizeof(usb));
  unsigned char *body = NULL;
  size_t len = 0;
  if (usb[0]) {
    http_drain(fd, r);
    if (usbpics_read(usb, &body, &len)) {
      send_error(fd, 404, "That picture isn't on the USB drive any more. Plug the drive back in and try again.");
      return;
    }
  } else if (!reset) {
    int rc = http_read_body(fd, r, &body, &len, USBPIC_MAX_BYTES);
    if (rc) {
      send_error(fd, rc == -2 ? 413 : 400, "Send a PNG, JPG, BMP, GIF or TGA picture (up to 32 MB).");
      return;
    }
  } else {
    http_drain(fd, r);
  }
  int sysicon_done = 0;
  if (sysicon_is(id) && (reset ? sysicon_custom(id) : sysicon_available(id))) { /* a system tile: its picture is a file of the console's */
    char err[300] = "";
    int rc = reset ? sysicon_reset(id, err, sizeof(err)) : sysicon_write(id, body, len, clear, err, sizeof(err));
    if (rc) {
      free(body);
      send_error(fd, 409, err);
      return;
    }
    if (!reset) {
      free(body);
      send_ok(fd, "Picture saved.");
      return;
    }
    sysicon_done = 1;
  }
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    free(body);
    if (sysicon_done) send_ok(fd, "Original picture back.");
    else send_error(fd, 500, h.err);
    return;
  }
  if (custom_set_icon(&h, id, reset ? NULL : body, len, clear) && !sysicon_done) send_error(fd, 409, h.err);
  else send_ok(fd, reset ? "Original picture back." : "Picture saved.");
  free(body);
  hh_close(&h);
}

static void handle_folder_preview(int fd, const char *query) {
  char items[1024] = "", color[16] = "blue", sv[8] = "";
  http_query_get(query, "items", items, sizeof(items));
  http_query_get(query, "color", color, sizeof(color));
  int style = !http_query_get(query, "style", sv, sizeof(sv)) ? atoi(sv) : 0;
  hh_t h;
  unsigned char *png = NULL;
  size_t len = 0;
  if (hh_open(&h, g_app_db, g_state_db)) {
    http_send_text(fd, 500, "text/plain", "no database");
    return;
  }
  int rc = folders_preview(&h, items, color, style, &png, &len);
  hh_close(&h);
  if (rc || !png) {
    http_send_text(fd, 500, "text/plain", "no preview");
    return;
  }
  http_send(fd, 200, "image/png", png, len, "Cache-Control: no-store\r\n");
  free(png);
}

static void handle_folder_icon(int fd, const char *query) {
  char id[32] = "", path[512];
  http_query_get(query, "id", id, sizeof(id));
  if (folders_icon_path(id, path, sizeof(path)) || send_file(fd, path, "image/png", ""))
    http_send_text(fd, 404, "text/plain", "no icon");
}

/* ------------------------------------------------------------------------- */
/* export and import of everything the manager manages                       */
/* ------------------------------------------------------------------------- */

#define IMPORT_MAX_BYTES (128u * 1024 * 1024)

static struct {
  backup_t *pending; /* an opened file waiting for the Import button */
  int token, job;
  volatile int done;
  backup_progress_t prog;
  char result[3200];
  time_t t0;
} g_imp;
static pthread_mutex_t g_imp_mx = PTHREAD_MUTEX_INITIALIZER;

static int dir_exists(const char *p) {
  struct stat st;
  return stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

static int usb_root(int i, char *out, size_t n) {
  if ((size_t)snprintf(out, n, g_usb_fmt, i) >= n) return 0;
  return dir_exists(out);
}

static void backup_file_name(char *out, size_t n) {
  time_t now = time(NULL);
  struct tm tm;
  char stamp[32] = "";
  if (localtime_r(&now, &tm)) strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M", &tm);
  snprintf(out, n, "HomeScreenManager-backup-%s.zip", stamp);
}

static int make_backup(strbuf_t *sb, char *err, size_t errsz) {
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    snprintf(err, errsz, "%.150s", h.err);
    return -1;
  }
  int rc = backup_export(&h, g_settings, sb);
  hh_close(&h);
  if (rc) snprintf(err, errsz, "Couldn't make the backup file.");
  return rc;
}

static void handle_export_download(int fd) {
  strbuf_t sb;
  sb_init(&sb);
  char err[200], name[96], hdr[200];
  if (make_backup(&sb, err, sizeof(err))) {
    sb_free(&sb);
    send_error(fd, 500, err);
    return;
  }
  backup_file_name(name, sizeof(name));
  snprintf(hdr, sizeof(hdr), "Content-Disposition: attachment; filename=\"%s\"\r\n", name);
  http_send(fd, 200, "application/zip", sb.data, sb.len, hdr);
  sb_free(&sb);
}

static void handle_export_usb(int fd) {
  strbuf_t sb;
  sb_init(&sb);
  char err[200], name[96], root[260], path[400];
  if (make_backup(&sb, err, sizeof(err))) {
    sb_free(&sb);
    send_error(fd, 500, err);
    return;
  }
  backup_file_name(name, sizeof(name));
  int saved = 0;
  for (int i = 0; i < 8 && !saved; i++) {
    if (!usb_root(i, root, sizeof(root))) continue;
    snprintf(path, sizeof(path), "%s/%s", root, name);
    FILE *f = fopen(path, "wb");
    if (!f) continue;
    size_t w = fwrite(sb.data, 1, sb.len, f);
    int closed = fclose(f) == 0;
    struct stat st;
    if (w == sb.len && closed && stat(path, &st) == 0 && (size_t)st.st_size == sb.len) saved = 1;
    else unlink(path);
  }
  if (!saved) {
    sb_free(&sb);
    send_error(fd, 409, "Couldn't write to a USB drive. Plug one in (exFAT or FAT32), then try again.");
    return;
  }
  hh_log("export: backup written to %s (%zu bytes)", path, sb.len);
  strbuf_t js;
  sb_init(&js);
  sb_puts(&js, "{\"ok\":true,\"path\":");
  sb_json_str(&js, path);
  sb_printf(&js, ",\"size\":%zu}", sb.len);
  send_json(fd, 200, &js);
  sb_free(&js);
  sb_free(&sb);
}

static int ends_with_zip(const char *s) {
  size_t n = strlen(s);
  return n > 4 && !strcasecmp(s + n - 4, ".zip");
}

static void handle_import_usb_files(int fd) {
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"files\":[");
  int first = 1;
  for (int i = 0; i < 8; i++) {
    char root[260];
    if (!usb_root(i, root, sizeof(root))) continue;
    DIR *d = opendir(root);
    if (!d) continue;
    struct dirent *e;
    while ((e = readdir(d))) {
      if (!ends_with_zip(e->d_name) || strncasecmp(e->d_name, "HomeScreenManager-backup", 24)) continue;
      char path[400];
      struct stat st;
      if ((size_t)snprintf(path, sizeof(path), "%s/%s", root, e->d_name) >= sizeof(path) || stat(path, &st) != 0 || !S_ISREG(st.st_mode))
        continue;
      sb_printf(&sb, "%s{\"path\":", first ? "" : ",");
      sb_json_str(&sb, path);
      sb_puts(&sb, ",\"name\":");
      sb_json_str(&sb, e->d_name);
      sb_printf(&sb, ",\"size\":%lld}", (long long)st.st_size);
      first = 0;
    }
    closedir(d);
  }
  sb_puts(&sb, "]}");
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

/* only a .zip on one of the USB drives, with no ".." in the way */
static int usb_zip_path_ok(const char *path) {
  if (!ends_with_zip(path) || strstr(path, "..")) return 0;
  for (int i = 0; i < 8; i++) {
    char root[260];
    if (!usb_root(i, root, sizeof(root))) continue;
    size_t rl = strlen(root);
    if (!strncmp(path, root, rl) && path[rl] == '/') return 1;
  }
  return 0;
}

static void handle_import_inspect(int fd, http_req_t *r) {
  char usb[400] = "";
  http_query_get(r->query, "usb", usb, sizeof(usb));
  unsigned char *body = NULL;
  size_t len = 0;
  if (g_import_running) {
    http_drain(fd, r);
    send_error(fd, 409, "Another long job (an import or a bulk change) is running. Please wait until it has finished.");
    return;
  }
  if (usb[0]) {
    http_drain(fd, r);
    struct stat st;
    FILE *f = usb_zip_path_ok(usb) && stat(usb, &st) == 0 && S_ISREG(st.st_mode) && (size_t)st.st_size <= IMPORT_MAX_BYTES
                  ? fopen(usb, "rb")
                  : NULL;
    if (!f) {
      send_error(fd, 400, "That backup file isn't on a USB drive any more. Plug the drive back in and try again.");
      return;
    }
    body = malloc((size_t)st.st_size + 1);
    len = body ? fread(body, 1, (size_t)st.st_size, f) : 0;
    fclose(f);
    if (!body || len != (size_t)st.st_size) {
      free(body);
      send_error(fd, 500, "Couldn't read the backup file from the USB drive.");
      return;
    }
  } else {
    int rc = http_read_body(fd, r, &body, &len, IMPORT_MAX_BYTES);
    if (rc) {
      send_error(fd, rc == -2 ? 413 : 400, "Send the backup file (a .zip of up to 128 MB).");
      return;
    }
  }
  char err[240] = "";
  backup_t *b = backup_open(body, len, err, sizeof(err));
  if (!b) {
    free(body);
    send_error(fd, 400, err[0] ? err : "That isn't a Home Screen Manager backup file.");
    return;
  }
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    backup_close(b);
    send_error(fd, 500, h.err);
    return;
  }
  strbuf_t sb;
  sb_init(&sb);
  backup_summary_json(&h, b, &sb);
  hh_close(&h);
  pthread_mutex_lock(&g_imp_mx);
  backup_close(g_imp.pending);
  g_imp.pending = b;
  int token = ++g_imp.token;
  pthread_mutex_unlock(&g_imp_mx);
  if (sb.len && sb.data[sb.len - 1] == '}') sb.len--; /* add the token to the object */
  sb_printf(&sb, ",\"token\":%d}", token);
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

/* the backup's settings.txt replaces the current settings file and is loaded */
static int import_settings(const char *text, size_t len) {
  char tmp[420];
  snprintf(tmp, sizeof(tmp), "%s.tmp", g_settings);
  FILE *f = fopen(tmp, "w");
  if (!f) return -1;
  size_t w = fwrite(text, 1, len, f);
  int closed = fclose(f) == 0;
  if (w != len || !closed || rename(tmp, g_settings) != 0) {
    unlink(tmp);
    return -1;
  }
  load_settings();
  upd_set_repo(g_cfg.repo);
  return 0;
}

static int create_big_thread(pthread_t *th, void *(*fn)(void *), void *arg);

static void *import_worker(void *arg) {
  backup_t *b = arg;
  hh_t h;
  char err[240] = "";
  int rc = -1;
  if (hh_open(&h, g_app_db, g_state_db) == 0) {
    folders_hold(1);
    rc = backup_apply(&h, b, &g_imp.prog, import_settings, err, sizeof(err));
    folders_hold(0);
    hh_close(&h);
  } else {
    snprintf(err, sizeof(err), "%.200s", h.err);
  }
  backup_close(b);
  strbuf_t sb;
  sb_init(&sb);
  const backup_progress_t *p = &g_imp.prog;
  if (rc == 0) {
    sb_printf(&sb, "{\"ok\":true,\"folders_made\":%d,\"folders_skipped\":%d,\"hidden\":%d,\"custom\":%d,\"order\":%d,\"settings\":%s,\"problems\":%d,\"notes\":",
              p->folders_made, p->folders_skipped, p->hidden_done, p->custom_done, p->order_done, p->settings_done ? "true" : "false",
              p->problems);
    sb_json_str(&sb, p->notes);
    sb_puts(&sb, "}");
    hh_log("import: %d folder(s) made, %d skipped, %d hidden, %d custom, order %d, %d problem(s)%s%s", p->folders_made,
           p->folders_skipped, p->hidden_done, p->custom_done, p->order_done, p->problems, p->notes[0] ? ": " : "", p->notes);
  } else {
    sb_puts(&sb, "{\"ok\":false,\"error\":");
    sb_json_str(&sb, err);
    sb_puts(&sb, "}");
    hh_log("import: not done: %s", err);
  }
  snprintf(g_imp.result, sizeof(g_imp.result), "%s", sb.data ? sb.data : "{\"ok\":false}");
  sb_free(&sb);
  if (rc == 0 && (p->folders_made || p->hidden_done || p->custom_done || p->order_done || p->settings_done)) request_home_refresh();
  g_imp.done = 1;
  g_import_running = 0;
  return NULL;
}

static void handle_import_apply(int fd, const char *query) {
  char v[16];
  int token = http_query_get(query, "token", v, sizeof(v)) ? 0 : atoi(v);
  if (g_import_running || folders_busy()) {
    send_error(fd, 409, "Another change is still being made. Please wait until it has finished.");
    return;
  }
  pthread_mutex_lock(&g_imp_mx);
  backup_t *b = g_imp.pending;
  int ok = b && token == g_imp.token;
  if (ok) g_imp.pending = NULL;
  pthread_mutex_unlock(&g_imp_mx);
  if (!ok) {
    send_error(fd, 409, "Choose the backup file again, then press Import.");
    return;
  }
  memset(&g_imp.prog, 0, sizeof(g_imp.prog));
  snprintf(g_imp.prog.phase, sizeof(g_imp.prog.phase), "Starting…");
  g_imp.result[0] = '\0';
  g_imp.done = 0;
  g_imp.t0 = time(NULL);
  g_imp.job++;
  g_import_running = 1;
  pthread_t t;
  /* The import can fill a background in a game that has no background entry, which needs a big stack
   * (the bulk jobs get 4 MB too). With the small default stack the whole program stopped there. */
  if (create_big_thread(&t, import_worker, b) != 0) {
    g_import_running = 0;
    backup_close(b);
    send_error(fd, 500, "Couldn't start the import.");
    return;
  }
  pthread_detach(t);
  strbuf_t sb;
  sb_init(&sb);
  sb_printf(&sb, "{\"ok\":true,\"job\":%d}", g_imp.job);
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

static void handle_import_job(int fd, const char *query) {
  char v[16];
  int job = http_query_get(query, "job", v, sizeof(v)) ? 0 : atoi(v);
  if (job == 0 || job != g_imp.job) {
    send_error(fd, 404, "Unknown import job.");
    return;
  }
  strbuf_t sb;
  sb_init(&sb);
  int done = g_imp.done;
  sb_printf(&sb, "{\"ok\":true,\"done\":%s,\"elapsed\":%ld,\"folder_i\":%d,\"folder_n\":%d,\"phase\":", done ? "true" : "false",
            (long)(time(NULL) - g_imp.t0), g_imp.prog.folder_i, g_imp.prog.folder_n);
  sb_json_str(&sb, g_imp.prog.phase);
  if (done) sb_printf(&sb, ",\"result\":%s", g_imp.result[0] ? g_imp.result : "{\"ok\":false}");
  sb_puts(&sb, "}");
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

/* ------------------------------------------------------------------------- */
/* bulk changes: a background for many games, and tidy names                 */
/* ------------------------------------------------------------------------- */

/* The language in use: the one chosen in the menu, or with "Same as the console" the console's own (as its browser last
 * said it), or before the console's browser has ever asked, the language of the device asking. English when we have no
 * list for it. */
static const char *lang_now(const char *alang) {
  static char from_dev[8];
  if (strcmp(g_cfg.lang, "auto")) return g_cfg.lang;
  if (g_cfg.console_lang[0]) return g_cfg.console_lang;
  lang_of_header(alang, from_dev, sizeof(from_dev));
  return from_dev[0] ? from_dev : "en";
}

/* /api/lang: the list of the language in use, for /i18n.js ({"English": "translation", ...}) */
static void handle_lang(int fd, const http_req_t *r) {
  const char *code = lang_now(r->alang);
  strbuf_t sb;
  sb_init(&sb);
  sb_printf(&sb, "{\"ok\":true,\"code\":\"%s\",\"setting\":\"%s\",\"console\":\"%s\",\"texts\":", code, g_cfg.lang, g_cfg.console_lang);
  const char *js = "{}";
  for (size_t i = 0; i < LANG_LISTS_N; i++)
    if (!strcmp(LANG_LISTS[i].code, code)) js = LANG_LISTS[i].json;
  sb_puts(&sb, js);
  sb_puts(&sb, "}");
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

/* The page, with the saved theme built in: <html lang="en"> becomes <html lang="en" data-theme="light">.
 * The server decides, so every device (the PC, the phone, the TV) shows the same theme at once. */
static void send_page(int fd, const char *html, size_t len) {
  static const char mark[] = "<html lang=\"en\"";
  size_t at = 0, ml = sizeof(mark) - 1;
  int found = 0;
  if (g_cfg.theme)
    for (at = 0; at + ml < len && at < 400; at++)
      if (!memcmp(html + at, mark, ml)) {
        found = 1;
        break;
      }
  if (!found) {
    http_send(fd, 200, "text/html; charset=utf-8", html, len, "Cache-Control: no-cache\r\n");
    return;
  }
  static const char add[] = " data-theme=\"light\"";
  size_t n = len + sizeof(add) - 1, cut = at + ml;
  char *buf = malloc(n);
  if (!buf) {
    http_send(fd, 200, "text/html; charset=utf-8", html, len, "Cache-Control: no-cache\r\n");
    return;
  }
  memcpy(buf, html, cut);
  memcpy(buf + cut, add, sizeof(add) - 1);
  memcpy(buf + cut + sizeof(add) - 1, html + cut, len - cut);
  http_send(fd, 200, "text/html; charset=utf-8", buf, n, "Cache-Control: no-cache\r\n");
  free(buf);
}

#define BULK_MAX_TILES 1500

/* Free space on the drive the backgrounds go to. (The tests can fake it with a file holding a number.) */


/* Read-only comparison for the "unknown" save titles in Settings > Saved Data (games in folders): everything the
 * console keeps for one game in a folder (The Last of Us Part I) next to one that isn't (Resident Evil Requiem), found
 * by their names: their rows in app.db and appinfo.db (only the values that differ), their rows in the save lists and
 * the files in their save folders. Written once at start-up to <data>/save_compare.txt. Nothing is changed: every
 * database is opened read-only. */
static int cmp_pick(hh_t *h, const char *like, const char *notlike, int want_folder, char *out, size_t n) {
  char sql[600];
  snprintf(sql, sizeof(sql),
           "SELECT titleId FROM main.tbl_contentinfo WHERE titleName LIKE ?1%s ORDER BY "
           "(titleId IN (SELECT title_id FROM hh.folder_items)) %s, (titleId LIKE 'PPSA%%') DESC LIMIT 1",
           notlike ? " AND titleName NOT LIKE ?2" : "", want_folder ? "DESC" : "ASC");
  sqlite3_stmt *st = NULL;
  out[0] = '\0';
  if (sqlite3_prepare_v2(h->db, sql, -1, &st, NULL) != SQLITE_OK) return -1;
  sqlite3_bind_text(st, 1, like, -1, SQLITE_STATIC);
  if (notlike) sqlite3_bind_text(st, 2, notlike, -1, SQLITE_STATIC);
  if (sqlite3_step(st) == SQLITE_ROW && sqlite3_column_text(st, 0)) snprintf(out, n, "%s", (const char *)sqlite3_column_text(st, 0));
  sqlite3_finalize(st);
  return out[0] ? 0 : -1;
}

static void cmp_val(sqlite3_stmt *q, int c, char *out, size_t n) {
  int ty = sqlite3_column_type(q, c);
  if (ty == SQLITE_NULL) snprintf(out, n, "NULL");
  else if (ty == SQLITE_BLOB) snprintf(out, n, "(blob %d bytes)", sqlite3_column_bytes(q, c));
  else snprintf(out, n, "'%.120s'", (const char *)sqlite3_column_text(q, c));
}

/* one table of a database: the first row of each game side by side, only the columns that differ */
static void cmp_table(FILE *out, sqlite3 *db, const char *schema, const char *table, const char *col, const char ids[2][16]) {
  char sql[400];
  snprintf(sql, sizeof(sql), "SELECT * FROM %s.\"%s\" WHERE \"%s\"=?1", schema, table, col);
  static char va[64][130], vb[64][130];
  char names[64][48];
  int cnt[2] = {0, 0}, nc = 0;
  for (int g = 0; g < 2; g++) {
    sqlite3_stmt *q = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &q, NULL) != SQLITE_OK) return;
    sqlite3_bind_text(q, 1, ids[g], -1, SQLITE_STATIC);
    nc = sqlite3_column_count(q);
    if (nc > 64) nc = 64;
    while (sqlite3_step(q) == SQLITE_ROW) {
      if (cnt[g]++ == 0)
        for (int c = 0; c < nc; c++) {
          snprintf(names[c], sizeof(names[c]), "%s", sqlite3_column_name(q, c));
          cmp_val(q, c, g ? vb[c] : va[c], sizeof(va[c]));
        }
    }
    sqlite3_finalize(q);
  }
  if (!cnt[0] && !cnt[1]) return;
  fprintf(out, "[%s] rows: %d | %d\n", table, cnt[0], cnt[1]);
  if (!cnt[0] || !cnt[1]) return;
  for (int c = 0; c < nc; c++)
    if (strcmp(va[c], vb[c])) fprintf(out, "  %s: %s | %s\n", names[c], va[c], vb[c]);
}

/* every table of a database with a column of that name */
static void cmp_db(FILE *out, sqlite3 *db, const char *schema, const char *col, const char ids[2][16]) {
  char sql[300];
  snprintf(sql, sizeof(sql), "SELECT name FROM %s.sqlite_master WHERE type='table' ORDER BY name", schema);
  sqlite3_stmt *t = NULL;
  if (sqlite3_prepare_v2(db, sql, -1, &t, NULL) != SQLITE_OK) return;
  while (sqlite3_step(t) == SQLITE_ROW) {
    char tn[200];
    snprintf(tn, sizeof(tn), "%s", (const char *)sqlite3_column_text(t, 0));
    char ps[300];
    snprintf(ps, sizeof(ps), "SELECT count(*) FROM pragma_table_info('%s', '%s') WHERE name='%s'", tn, schema, col);
    sqlite3_stmt *p = NULL;
    int has = 0;
    if (!strchr(tn, '\'') && sqlite3_prepare_v2(db, ps, -1, &p, NULL) == SQLITE_OK) {
      if (sqlite3_step(p) == SQLITE_ROW) has = sqlite3_column_int(p, 0);
      sqlite3_finalize(p);
    }
    if (has) cmp_table(out, db, schema, tn, col, ids);
  }
  sqlite3_finalize(t);
}

static void cmp_open(FILE *out, const char *path, const char *col, const char ids[2][16], int keyval) {
  sqlite3 *db = NULL;
  if (sqlite3_open_v2(path, &db, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK) {
    if (db) sqlite3_close(db);
    return;
  }
  sqlite3_busy_timeout(db, 2000);
  fprintf(out, "\n######## %s\n", path);
  if (!keyval) cmp_db(out, db, "main", col, ids);
  else { /* appinfo.db: one row per key, so key by key */
    sqlite3_stmt *q = NULL;
    const char *sql = "SELECT key, max(CASE WHEN titleId=?1 THEN coalesce(quote(val),'NULL') END), "
                      "max(CASE WHEN titleId=?2 THEN coalesce(quote(val),'NULL') END) FROM tbl_appinfo "
                      "WHERE titleId IN (?1, ?2) GROUP BY key ORDER BY key";
    if (sqlite3_prepare_v2(db, sql, -1, &q, NULL) == SQLITE_OK) {
      sqlite3_bind_text(q, 1, ids[0], -1, SQLITE_STATIC);
      sqlite3_bind_text(q, 2, ids[1], -1, SQLITE_STATIC);
      while (sqlite3_step(q) == SQLITE_ROW) {
        const char *a = (const char *)sqlite3_column_text(q, 1), *b = (const char *)sqlite3_column_text(q, 2);
        if (!a || !b || strcmp(a, b))
          fprintf(out, "  %s: %.120s | %.120s\n", (const char *)sqlite3_column_text(q, 0), a ? a : "(none)", b ? b : "(none)");
      }
      sqlite3_finalize(q);
    }
  }
  sqlite3_close(db);
}

static void compare_saves(const char *appinfo) {
  char path[400];
  snprintf(path, sizeof(path), "%s/save_probe.txt", g_data_dir);
  unlink(path); /* the earlier save look is gone */
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db) != 0) return;
  char ids[2][16];
  cmp_pick(&h, "%Last of Us%Part I%", "%Part II%", 1, ids[0], sizeof(ids[0]));
  cmp_pick(&h, "%Resident Evil Requiem%", NULL, 0, ids[1], sizeof(ids[1]));
  if (!ids[0][0] || !ids[1][0]) {
    hh_log("saves: comparison skipped (%s not installed)", !ids[0][0] ? "The Last of Us Part I" : "Resident Evil Requiem");
    hh_close(&h);
    return;
  }
  snprintf(path, sizeof(path), "%s/save_compare.txt", g_data_dir);
  FILE *out = fopen(path, "w");
  if (!out) {
    hh_close(&h);
    return;
  }
  int inf[2];
  for (int g = 0; g < 2; g++) {
    sqlite3_stmt *st = NULL;
    inf[g] = 0;
    if (sqlite3_prepare_v2(h.db, "SELECT count(*) FROM hh.folder_items WHERE title_id=?1", -1, &st, NULL) == SQLITE_OK) {
      sqlite3_bind_text(st, 1, ids[g], -1, SQLITE_STATIC);
      if (sqlite3_step(st) == SQLITE_ROW) inf[g] = sqlite3_column_int(st, 0);
      sqlite3_finalize(st);
    }
  }
  fprintf(out, "Saves: what the console keeps for %s (The Last of Us Part I, %s) | %s (Resident Evil Requiem, %s). "
               "Read-only, only values that differ.\n\n######## app.db\n",
          ids[0], inf[0] ? "in a folder" : "not in a folder", ids[1], inf[1] ? "in a folder" : "not in a folder");
  cmp_db(out, h.db, "main", "titleId", ids);
  hh_close(&h);
  cmp_open(out, appinfo, "titleId", ids, 1);
  /* the console's save lists (PS4 and PS5, each user): every row, not only the differences */
  static const char *roots[] = {"/system_data/savedata_prospero", "/system_data/savedata"};
  for (size_t r = 0; r < 2; r++) {
    const char *root = roots[r];
#ifdef HH_HOST
    char hr[300];
    if (!getenv("HH_SAVE_ROOT")) break;
    snprintf(hr, sizeof(hr), "%s/%s", getenv("HH_SAVE_ROOT"), r ? "savedata" : "savedata_prospero");
    root = hr;
#endif
    DIR *d = opendir(root);
    struct dirent *e;
    while (d && (e = readdir(d))) {
      if (e->d_name[0] == '.') continue;
      char dbp[600];
      snprintf(dbp, sizeof(dbp), "%s/%s/db/user/savedata.db", root, e->d_name);
      sqlite3 *db = NULL;
      if (sqlite3_open_v2(dbp, &db, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK) {
        if (db) sqlite3_close(db);
        continue;
      }
      fprintf(out, "\n######## %s\n", dbp);
      for (int g = 0; g < 2; g++) {
        sqlite3_stmt *q = NULL;
        int rows = 0;
        if (sqlite3_prepare_v2(db, "SELECT * FROM savedata WHERE title_id=?1 LIMIT 6", -1, &q, NULL) == SQLITE_OK) {
          sqlite3_bind_text(q, 1, ids[g], -1, SQLITE_STATIC);
          while (sqlite3_step(q) == SQLITE_ROW) {
            rows++;
            fprintf(out, "  %s:", ids[g]);
            for (int c = 0; c < sqlite3_column_count(q); c++) {
              char v[130];
              cmp_val(q, c, v, sizeof(v));
              fprintf(out, " %s=%s", sqlite3_column_name(q, c), v);
            }
            fprintf(out, "\n");
          }
          sqlite3_finalize(q);
        }
        if (!rows) fprintf(out, "  %s: no rows\n", ids[g]);
      }
      sqlite3_close(db);
    }
    if (d) closedir(d);
  }
  /* the files in the games' own save folders (names and sizes) */
  fprintf(out, "\n######## save folders\n");
  {
    const char *home = "/user/home";
#ifdef HH_HOST
    home = getenv("HH_SAVE_HOME") ? getenv("HH_SAVE_HOME") : "/nonexistent";
#endif
    static const char *subs[] = {"savedata_prospero", "savedata_prospero_meta", "savedata", "savedata_meta"};
    DIR *hd = opendir(home);
    struct dirent *ue;
    int lines = 0;
    while (hd && (ue = readdir(hd)) && lines < 80) {
      if (ue->d_name[0] == '.') continue;
      for (size_t k = 0; k < 4; k++)
        for (int g = 0; g < 2; g++) {
          char gd[600];
          snprintf(gd, sizeof(gd), "%s/%s/%s/%s", home, ue->d_name, subs[k], ids[g]);
          DIR *sd = opendir(gd);
          if (!sd) continue;
          fprintf(out, "  %s\n", gd);
          lines++;
          struct dirent *fe;
          while ((fe = readdir(sd)) && lines < 80) {
            if (fe->d_name[0] == '.') continue;
            char fp[900];
            struct stat st;
            snprintf(fp, sizeof(fp), "%s/%s", gd, fe->d_name);
            if (lstat(fp, &st) == 0) fprintf(out, "    %s%s (%lld bytes)\n", fe->d_name, S_ISDIR(st.st_mode) ? "/" : "", (long long)st.st_size);
            lines++;
          }
          closedir(sd);
        }
    }
    if (hd) closedir(hd);
  }
  fclose(out);
  hh_log("saves: %s (in a folder) and %s (not in a folder) compared (read-only), see save_compare.txt", ids[0], ids[1]);
}

/* Read-only search, once at start-up: where the console still keeps an old copy of a folder tile (an old name or the
 * old port 8090), since ps4mount's registering brought old folder data back. Looks in every file of the folders
 * (HHFD...) in the apps and appmeta folders and in the console's database folder. Nothing is changed. */
static int old_hit(const char *path, const char **needles, int nn, int *which) {
  FILE *f = fopen(path, "rb");
  if (!f) return 0;
  static char buf[65536 + 64];
  size_t keep = 0, got;
  long long total = 0;
  int found = 0;
  while (!found && total < 96LL * 1024 * 1024 && (got = fread(buf + keep, 1, 65536, f)) > 0) {
    size_t len = keep + got;
    total += (long long)got;
    for (int k = 0; k < nn && !found; k++) {
      size_t nl = strlen(needles[k]);
      for (size_t i = 0; i + nl <= len; i++)
        if (buf[i] == needles[k][0] && !memcmp(buf + i, needles[k], nl)) {
          found = 1;
          *which = k;
          break;
        }
    }
    keep = len < 48 ? len : 48; /* a word cut at the end of one piece is found in the next */
    memmove(buf, buf + len - keep, keep);
  }
  fclose(f);
  return found;
}

static void old_walk(const char *dir, int depth, int only_folders, const char **needles, int nn, int *hits, int *files) {
  DIR *d = opendir(dir);
  if (!d) return;
  struct dirent *e;
  while ((e = readdir(d)) && *hits < 20) {
    if (e->d_name[0] == '.') continue;
    if (only_folders && strncmp(e->d_name, "HHFD", 4) && strncmp(e->d_name, "BREZ", 4)) continue; /* folder tiles, Breeze */
    char p[1200];
    snprintf(p, sizeof(p), "%s/%s", dir, e->d_name);
    struct stat st;
    if (lstat(p, &st) != 0) continue;
    if (S_ISDIR(st.st_mode)) {
      if (depth < 4) old_walk(p, depth + 1, 0, needles, nn, hits, files);
    } else if (S_ISREG(st.st_mode)) {
      int k = 0;
      (*files)++;
      if (old_hit(p, needles, nn, &k)) {
        hh_log("old folder look: %s holds \"%s\"", p, needles[k]);
        (*hits)++;
      }
    }
  }
  closedir(d);
}

static void leftover_tile_look(const char *sysmeta, const char *mms);
static void old_folder_look(void) {
  static const char *needles[] = {"8090/folder/HHFD", "Superheroes", "BREZ00001", "Breeze"};
  int hits = 0, files = 0;
  char sysmeta[300] = "/system_data/priv/appmeta", mms[300] = "/system_data/priv/mms";
#ifdef HH_HOST
  if (!getenv("HH_OLDLOOK_SYS")) return;
  snprintf(sysmeta, sizeof(sysmeta), "%s/appmeta", getenv("HH_OLDLOOK_SYS"));
  snprintf(mms, sizeof(mms), "%s/mms", getenv("HH_OLDLOOK_SYS"));
#endif
  old_walk(folders_app_dir(), 0, 1, needles, 4, &hits, &files);
  old_walk(g_appmeta_dir, 0, 1, needles, 4, &hits, &files);
  old_walk(sysmeta, 0, 1, needles, 4, &hits, &files);
  old_walk(mms, 0, 0, needles, 4, &hits, &files);
  hh_log("old folder look (read-only): %d file(s) searched for an old folder name, the old port 8090 or Breeze (BREZ00001), %d hold one", files, hits);
  leftover_tile_look(sysmeta, mms);
}

/* Read-only, once at start-up, right after the old folder look: where the console still keeps the tiles that have
 * nothing behind them (leftover_apps.txt, second list) and the old folder tiles the clean-up removed in this run, to
 * see why such a deleted game or folder comes back. Their picture folders and the console's database folder are
 * looked at. Nothing is changed. */
static void leftover_tile_look(const char *sysmeta, const char *mms) {
  for (int i = 0; i < 120 && !folders_sweep_ran(); i++) usleep(500000); /* the start-up clean-up first (at most a minute) */
  char lp[600], line[300], ids[24][16];
  int n = folders_swept_ids(ids, 16), in_list = 0;
  snprintf(lp, sizeof(lp), "%s/leftover_apps.txt", g_data_dir);
  FILE *f = fopen(lp, "r");
  while (f && n < 24 && fgets(line, sizeof(line), f)) {
    if (strstr(line, "with nothing behind them")) in_list = 1;
    else if (in_list) {
      char id[16] = "";
      if (sscanf(line, "%15s", id) == 1 && hh_valid_tid(id)) snprintf(ids[n++], sizeof(ids[0]), "%s", id);
    }
  }
  if (f) fclose(f);
  if (!n) return;
  const char *needles[24];
  char found[600] = "";
  for (int i = 0; i < n; i++) {
    needles[i] = ids[i];
    const char *dirs[2] = {g_appmeta_dir, sysmeta};
    for (int d = 0; d < 2; d++) {
      char p[700];
      struct stat st;
      snprintf(p, sizeof(p), "%s/%s", dirs[d], ids[i]);
      size_t l = strlen(found);
      if (stat(p, &st) == 0 && l + strlen(p) + 3 < sizeof(found)) snprintf(found + l, sizeof(found) - l, "%s%s", l ? ", " : "", p);
    }
  }
  int hits = 0, files = 0;
  DIR *d = opendir(mms);
  struct dirent *e;
  while (d && (e = readdir(d)) && hits < 20) {
    if (e->d_name[0] == '.') continue;
    char p[700];
    struct stat st;
    snprintf(p, sizeof(p), "%s/%s", mms, e->d_name);
    if (lstat(p, &st) != 0 || !S_ISREG(st.st_mode)) continue;
    int k = 0;
    files++;
    if (old_hit(p, needles, n, &k)) {
      hh_log("leftover tile look: %s holds %s", p, needles[k]);
      hits++;
    }
  }
  if (d) closedir(d);
  hh_log("leftover tile look (read-only): %d tile(s) with nothing behind them or old folder tile(s) removed, %d database file(s) searched, %d hold one; picture folders still there: %s",
         n, files, hits, found[0] ? found : "none");
}
static void *old_folder_look_thread(void *arg) {
  (void)arg;
#ifdef HH_HOST
  sleep(1);
#else
  sleep(20); /* after the start-up work, so the start isn't slowed down */
#endif
  old_folder_look();
  return NULL;
}

static unsigned long long appmeta_free(void) {
  const char *ff = getenv("HH_TEST_FREE_FILE");
  if (ff) {
    FILE *f = fopen(ff, "r");
    if (f) {
      unsigned long long v = 0;
      int ok = fscanf(f, "%llu", &v) == 1;
      fclose(f);
      if (ok) return v;
    }
  }
  struct statvfs sv;
  if (statvfs(g_appmeta_dir, &sv) != 0) return ~0ULL; /* can't tell: don't block */
  return (unsigned long long)sv.f_bavail * sv.f_frsize;
}
static struct {
  int job;
  volatile int done;
  int i, n;
  char phase[200];
  char result[2000];
  time_t t0;
} g_bk;
static int g_bulk_ow, g_bulk_oh;

static void bulk_prep_path(char *out, size_t n) { snprintf(out, n, "%s/bulk_background.jpg", g_data_dir); }
static void bulk_prefs_path(char *out, size_t n) { snprintf(out, n, "%s/bulk.json", g_data_dir); }

static long bk_now_ms(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (long)(ts.tv_sec * 1000L + ts.tv_nsec / 1000000L);
}

/* Reads a JSON request body. On error the reply is sent and -1 returned. */
static int read_json(int fd, http_req_t *r, size_t max, unsigned char **buf, size_t *len, json_tok_t **toks, int *nt) {
  *buf = NULL;
  *toks = NULL;
  *len = 0;
  if (http_read_body(fd, r, buf, len, max)) {
    send_error(fd, 400, "Bad request.");
    return -1;
  }
  int maxt = (int)(*len / 2) + 16;
  if (maxt > 60000) maxt = 60000;
  *toks = malloc(sizeof(json_tok_t) * (size_t)maxt);
  if (!*toks) {
    free(*buf);
    send_error(fd, 500, "Out of memory.");
    return -1;
  }
  *nt = json_parse((const char *)*buf, *len, *toks, maxt);
  if (*nt < 1) {
    free(*buf);
    free(*toks);
    send_error(fd, 400, "That isn't valid JSON.");
    return -1;
  }
  return 0;
}

static int ids_from_json(const char *js, json_tok_t *t, int nt, int arr, char (*ids)[16], int max) {
  int n = 0;
  for (int i = 0, e; arr >= 0 && (e = json_at(t, nt, arr, i)) >= 0 && n < max; i++) {
    char tid[32];
    if (json_str(js, t, e, tid, sizeof(tid)) < 0 || !hh_valid_tid(tid)) continue;
    snprintf(ids[n++], 16, "%.15s", tid);
  }
  return n;
}

static int json_flag(const char *js, json_tok_t *t, int nt, const char *key) {
  int v = json_get(js, t, nt, 0, key);
  return v >= 0 && t[v].type == JSON_PRIM && js[t[v].start] == 't';
}

/* a copy of the home screen database first, so a bulk change can always be undone */
static void bulk_backup(void) {
  char to[400], err[256] = "";
  snprintf(to, sizeof(to), "%s/app.db.before-bulk", g_backup_dir);
  if (hh_copy_db(g_app_db, to, err, sizeof(err))) hh_log("bulk: couldn't copy the database first: %s", err);
}

static void handle_bulk_info(int fd, http_req_t *r) {
  unsigned char *buf;
  size_t len;
  json_tok_t *t;
  int nt;
  if (read_json(fd, r, 256 * 1024, &buf, &len, &t, &nt)) return;
  char (*ids)[16] = calloc(BULK_MAX_TILES, 16);
  int n = ids ? ids_from_json((const char *)buf, t, nt, json_get((const char *)buf, t, nt, 0, "ids"), ids, BULK_MAX_TILES) : 0;
  free(buf);
  free(t);
  hh_t h;
  if (!ids || hh_open(&h, g_app_db, g_state_db)) {
    free(ids);
    send_error(fd, 500, "Couldn't read the home screen database.");
    return;
  }
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"tiles\":");
  custom_bulk_info_json(&h, ids, n, &sb);
  sb_puts(&sb, "}");
  send_json(fd, 200, &sb);
  sb_free(&sb);
  hh_close(&h);
  free(ids);
}

static void handle_bulk_prefs_get(int fd) {
  char path[420];
  bulk_prefs_path(path, sizeof(path));
  size_t len = 0;
  unsigned char *b = NULL;
  FILE *f = fopen(path, "rb");
  if (f) {
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz > 0 && sz < 32 * 1024 && (b = malloc((size_t)sz + 1)) && fread(b, 1, (size_t)sz, f) == (size_t)sz) len = (size_t)sz;
    else {
      free(b);
      b = NULL;
    }
    fclose(f);
  }
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"prefs\":");
  if (b && len) sb_putn(&sb, (const char *)b, len);
  else sb_puts(&sb, "{}");
  sb_puts(&sb, "}");
  send_json(fd, 200, &sb);
  sb_free(&sb);
  free(b);
}

static void handle_bulk_prefs_set(int fd, http_req_t *r) {
  unsigned char *buf;
  size_t len;
  json_tok_t *t;
  int nt;
  if (read_json(fd, r, 16 * 1024, &buf, &len, &t, &nt)) return;
  if (t[0].type != JSON_OBJ) {
    free(buf);
    free(t);
    send_error(fd, 400, "The settings must be a JSON object.");
    return;
  }
  char path[420], tmp[430];
  bulk_prefs_path(path, sizeof(path));
  snprintf(tmp, sizeof(tmp), "%s.tmp", path);
  FILE *f = fopen(tmp, "wb");
  int ok = f && fwrite(buf, 1, len, f) == len;
  if (f) ok = (fclose(f) == 0) && ok;
  if (ok) ok = rename(tmp, path) == 0;
  if (!ok) unlink(tmp);
  free(buf);
  free(t);
  if (!ok) send_error(fd, 500, "Couldn't save the settings.");
  else send_ok(fd, "Saved.");
}

static void handle_bulk_rename(int fd, http_req_t *r) {
  unsigned char *buf;
  size_t len;
  json_tok_t *t;
  int nt;
  if (g_import_running) {
    http_drain(fd, r);
    send_error(fd, 409, "Another long job (an import or a bulk change) is running. Please wait until it has finished.");
    return;
  }
  if (read_json(fd, r, 512 * 1024, &buf, &len, &t, &nt)) return;
  if (t[0].type != JSON_ARR) {
    free(buf);
    free(t);
    send_error(fd, 400, "Send a list of {id, name}.");
    return;
  }
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    free(buf);
    free(t);
    send_error(fd, 500, h.err);
    return;
  }
  bulk_backup();
  strbuf_t sb, fails;
  sb_init(&sb);
  sb_init(&fails);
  int changed = 0, failed = 0;
  long t0 = bk_now_ms();
  for (int i = 0, e; (e = json_at(t, nt, 0, i)) >= 0 && i < BULK_MAX_TILES; i++) {
    char id[32], name[400];
    int vi = json_get((const char *)buf, t, nt, e, "id"), vn = json_get((const char *)buf, t, nt, e, "name");
    if (vi < 0 || vn < 0 || json_str((const char *)buf, t, vi, id, sizeof(id)) < 0 || json_str((const char *)buf, t, vn, name, sizeof(name)) < 0)
      continue;
    if (!name[0]) continue; /* never an empty name */
    if (custom_set_name_tool(&h, id, name) == 0) {
      changed++;
    } else {
      if (failed < 20) {
        sb_printf(&fails, "%s{\"id\":", failed ? "," : "");
        sb_json_str(&fails, id);
        sb_puts(&fails, ",\"error\":");
        sb_json_str(&fails, h.err);
        sb_puts(&fails, "}");
      }
      hh_log("bulk names: %s was not renamed: %s", id, h.err);
      failed++;
    }
  }
  hh_log("bulk names: %d renamed, %d failed, %ld ms", changed, failed, bk_now_ms() - t0);
  sb_printf(&sb, "{\"ok\":true,\"changed\":%d,\"failed_count\":%d,\"failed\":[%s]}", changed, failed, fails.data ? fails.data : "");
  send_json(fd, 200, &sb);
  /* No restart: the game library and the folders read the names fresh when they are opened. Only the tiles on the home screen
   * keep the old name until the next refresh, and the page says so. */
  sb_free(&sb);
  sb_free(&fails);
  hh_close(&h);
  free(buf);
  free(t);
}

static void handle_bulk_rename_undo(int fd, http_req_t *r) {
  unsigned char *buf;
  size_t len;
  json_tok_t *t;
  int nt;
  if (g_import_running) {
    http_drain(fd, r);
    send_error(fd, 409, "Another long job (an import or a bulk change) is running. Please wait until it has finished.");
    return;
  }
  if (read_json(fd, r, 256 * 1024, &buf, &len, &t, &nt)) return;
  char (*ids)[16] = calloc(BULK_MAX_TILES, 16);
  hh_t h;
  if (!ids || hh_open(&h, g_app_db, g_state_db)) {
    free(buf);
    free(t);
    free(ids);
    send_error(fd, 500, "Couldn't read the home screen database.");
    return;
  }
  /* all: every name the cleanup changed (and with hand: the ones you gave by hand too). ids: those games, to the original. */
  int all = json_flag((const char *)buf, t, nt, "all"), hand = json_flag((const char *)buf, t, nt, "hand");
  int n = all ? custom_renamed_ids(&h, ids, BULK_MAX_TILES)
              : ids_from_json((const char *)buf, t, nt, json_get((const char *)buf, t, nt, 0, "ids"), ids, BULK_MAX_TILES);
  bulk_backup();
  int back = 0;
  for (int i = 0; i < n; i++) {
    if (all) {
      if (custom_undo_names(&h, ids[i], hand) > 0) back++;
    } else if (custom_set_name(&h, ids[i], NULL) == 0) {
      back++;
    }
  }
  hh_log("bulk names: %d name(s) put back%s", back, all ? (hand ? " (the cleanup's and the ones by hand)" : " (the cleanup's only)") : "");
  strbuf_t sb;
  sb_init(&sb);
  sb_printf(&sb, "{\"ok\":true,\"changed\":%d}", back);
  send_json(fd, 200, &sb);
  sb_free(&sb);
  hh_close(&h); /* no restart here either, see the renaming */
  free(ids);
  free(buf);
  free(t);
}

/* the chosen picture, cropped to 16:9 and kept as a 4K JPEG for the bulk run */
static void handle_bulk_bg_prepare(int fd, http_req_t *r) {
  unsigned char *body;
  size_t len;
  if (g_import_running) {
    http_drain(fd, r);
    send_error(fd, 409, "Another long job (an import or a bulk change) is running. Please wait until it has finished.");
    return;
  }
  if (read_picture(fd, r, 0, &body, &len)) return;
  long t0 = bk_now_ms();
  int ow = 0, oh = 0;
  if (icon_dims(body, len, &ow, &oh) != 0) {
    free(body);
    send_error(fd, 400, "That picture couldn't be read. Use a PNG, JPG, BMP, GIF or TGA picture (HEIC and WebP aren't supported).");
    return;
  }
  uint8_t *rgba = icon_load_cover(body, len, TEX_BG_W, TEX_BG_H);
  unsigned char *jpg = NULL;
  size_t jl = 0;
  free(body);
  if (!rgba || img_encode_jpg(rgba, TEX_BG_W, TEX_BG_H, 90, &jpg, &jl) != 0) {
    free(rgba);
    free(jpg);
    send_error(fd, 400, "That picture couldn't be read. Use a PNG, JPG, BMP, GIF or TGA picture (HEIC and WebP aren't supported).");
    return;
  }
  free(rgba);
  char path[420], tmp[430];
  bulk_prep_path(path, sizeof(path));
  snprintf(tmp, sizeof(tmp), "%s.tmp", path);
  FILE *f = fopen(tmp, "wb");
  int ok = f && fwrite(jpg, 1, jl, f) == jl;
  if (f) ok = (fclose(f) == 0) && ok;
  if (ok) ok = rename(tmp, path) == 0;
  if (!ok) unlink(tmp);
  free(jpg);
  if (!ok) {
    send_error(fd, 500, "Couldn't save the prepared picture on the console.");
    return;
  }
  g_bulk_ow = ow;
  g_bulk_oh = oh;
  hh_log("bulk background: picture %dx%d prepared in %ld ms (%zu bytes)", ow, oh, bk_now_ms() - t0, jl);
  strbuf_t sb;
  sb_init(&sb);
  sb_printf(&sb, "{\"ok\":true,\"width\":%d,\"height\":%d,\"bytes\":%zu,\"ms\":%ld}", ow, oh, jl, bk_now_ms() - t0);
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

static void handle_bulk_bg_preview(int fd) {
  char path[420];
  bulk_prep_path(path, sizeof(path));
  if (send_file(fd, path, "image/jpeg", "Cache-Control: no-cache\r\n")) http_send_text(fd, 404, "text/plain", "no picture prepared");
}

typedef struct {
  char (*ids)[16];
  int n, overwrite;
} bkjob_t;

/* A job thread with a roomy stack: the background code keeps large layout tables on it, and the
 * console's default thread stack is small. */
static int create_big_thread(pthread_t *th, void *(*fn)(void *), void *arg) {
  pthread_attr_t at;
  pthread_attr_init(&at);
  pthread_attr_setstacksize(&at, 4u * 1024 * 1024);
  int rc = pthread_create(th, &at, fn, arg);
  pthread_attr_destroy(&at);
  return rc;
}

static void *bulk_bg_worker(void *arg) {
  bkjob_t *j = arg;
  hh_t h;
  int applied = 0, no_entry = 0, already = 0, failed = 0, folders = 0, stopped = 0, sys = 0;
  sysbg_blob_t sblob;
  int have_sblob = 0;
  char first_err[300] = "";
  long t0 = bk_now_ms(), enc_ms = 0, reused = 0, linked = 0, copied = 0;
  char path[420];
  bulk_prep_path(path, sizeof(path));
  unsigned char *jpg = NULL;
  size_t jl = 0;
  FILE *f = fopen(path, "rb");
  if (f) {
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz > 0 && (jpg = malloc((size_t)sz)) && fread(jpg, 1, (size_t)sz, f) == (size_t)sz) jl = (size_t)sz;
    else {
      free(jpg);
      jpg = NULL;
    }
    fclose(f);
  }
  if (jpg && hh_open(&h, g_app_db, g_state_db) == 0) {
    folders_hold(1);
    folders_defer_install(1);
    custom_bulk_begin();
    custom_set_small(g_cfg.bulk_raw ? 3 : 0); /* test switch: the picture as it is */
    /* Two rounds: the folders first, registered with one install, then the games and the rest. The install
       makes the console put its own pictures back into the PS5 games, so it must come before them. */
    int done_n = 0;
    for (int round = 0; round < 2; round++) {
    if (round == 1 && folders) {
      snprintf(g_bk.phase, sizeof(g_bk.phase), "Registering the %d folder(s) with the console…", folders);
      int notreg = folders_install_pending(&h);
      hh_log("bulk background: %d folder(s) registered with one install, %d not registered", folders, notreg);
    }
    if (round == 1) folders_defer_install(0);
    for (int i = 0; i < j->n; i++) {
      const char *id = j->ids[i];
      if ((strncmp(id, "HHFD", 4) == 0) != (round == 0)) continue;
      g_bk.i = ++done_n;
      snprintf(g_bk.phase, sizeof(g_bk.phase), "Applying the background… %d of %d", done_n, j->n);
      if (getenv("HH_BULK_DELAY_MS")) usleep((useconds_t)atoi(getenv("HH_BULK_DELAY_MS")) * 1000); /* tests only */
      if (appmeta_free() < 96ULL * 1024 * 1024) {
        stopped = 1; /* the drive is almost full: stop here, what is done stays and can be undone */
        snprintf(first_err, sizeof(first_err), "The console's drive is almost full, so the job stopped.");
        break;
      }
      if (!strncmp(id, "HHFD", 4)) {
        /* a folder: its tile files are written now and all folders are registered with one install at the end */
        char old[400];
        if (!j->overwrite && folders_bg_path(id, old, sizeof(old)) == 0) {
          already++;
          continue;
        }
        if (folders_set_bg(&h, id, jpg, jl) == 0) {
          applied++;
          folders++;
        } else {
          if (!failed) snprintf(first_err, sizeof(first_err), "%s: %.200s", id, h.err);
          hh_log("bulk background: folder %s failed: %.200s", id, h.err);
          failed++;
        }
        continue;
      }
      if (sysbg_available(id)) { /* a system tile: the console's own background file, written once per run from one converted picture */
        if (!j->overwrite && sysbg_custom(id)) {
          already++;
          continue;
        }
        char serr[300] = "";
        int rc = 0;
        if (!have_sblob) {
          snprintf(g_bk.phase, sizeof(g_bk.phase), "Converting the picture for the system tiles…");
          rc = sysbg_prepare(jpg, jl, &sblob, serr, sizeof(serr));
          have_sblob = rc == 0;
        }
        if (rc == 0) rc = sysbg_write(id, &sblob, serr, sizeof(serr));
        if (rc == 0) {
          applied++;
          sys++;
        } else {
          if (!failed) snprintf(first_err, sizeof(first_err), "%s: %.200s", id, serr);
          hh_log("bulk background: system tile %s failed: %.200s", id, serr);
          failed++;
        }
        continue;
      }
      if (!custom_can_bg(&h, id)) {
        /* a game or app without a background entry: fill the empty slots of the database (the system
           tiles are left out, the home screen doesn't keep a background written for them) */
        if (!strncmp(id, "NPXS", 4)) {
          no_entry++;
          continue;
        }
        int rc = custom_try_bg(&h, id, jpg, jl, path);
        if (rc == 0) applied++;
        else if (rc == -2) no_entry++;
        else {
          if (!failed) snprintf(first_err, sizeof(first_err), "%s: %.200s", id, h.err);
          hh_log("bulk background: %s failed: %.200s", id, h.err);
          failed++;
        }
        continue;
      }
      if (!j->overwrite && custom_has_bg(&h, id)) {
        already++;
        continue;
      }
      if (custom_set_bg_prepared(&h, id, jpg, jl, path) == 0) applied++;
      else {
        if (!failed) snprintf(first_err, sizeof(first_err), "%s: %.200s", id, h.err);
        hh_log("bulk background: %s failed: %.200s", id, h.err);
        failed++;
      }
    }
    }
    custom_set_small(0);
    custom_bulk_end(&enc_ms, &reused, &linked, &copied);
    folders_hold(0);
    if (have_sblob) sysbg_blob_free(&sblob);
    hh_close(&h);
  } else {
    snprintf(first_err, sizeof(first_err), "The prepared picture or the database couldn't be opened.");
    failed = j->n;
  }
  free(jpg);
  long total = bk_now_ms() - t0;
  hh_log("bulk background: %d applied, %d without a background entry, %d already set by you, %d failed, %d of them folders, %d system tile(s); "
         "%ld ms in all, %ld ms converting, %ld converted file(s) reused (%ld linked, %ld copied)%s",
         applied, no_entry, already, failed, folders, sys, total, enc_ms, reused, linked, copied,
         stopped ? "; STOPPED: the drive is almost full" : "");
  {
    long t_find, t_files, t_db, t_clean, t_src;
    custom_bulk_times(&t_find, &t_files, &t_db, &t_clean, &t_src);
    hh_log("bulk background timing: %ld ms finding the cells and reading the originals, %ld ms making the files (link, copy or convert), "
           "%ld ms updating the database, %ld ms removing earlier files, %ld ms for the source pictures and saved records "
           "(%ld ms in all; the rest is everything else, such as writing the log and the folder tiles)",
           t_find, t_files, t_db, t_clean, t_src, total);
  }
  strbuf_t sb;
  sb_init(&sb);
  sb_printf(&sb, "{\"ok\":true,\"applied\":%d,\"no_entry\":%d,\"already_set\":%d,\"failed\":%d,\"folders\":%d,\"system\":%d,\"ms\":%ld,\"converting_ms\":%ld,\"reused\":%ld,\"linked\":%ld,\"copied\":%ld,\"stopped\":%s,\"error\":",
            applied, no_entry, already, failed, folders, sys, total, enc_ms, reused, linked, copied, stopped ? "true" : "false");
  sb_json_str(&sb, first_err);
  sb_puts(&sb, "}");
  snprintf(g_bk.result, sizeof(g_bk.result), "%s", sb.data ? sb.data : "{\"ok\":false}");
  sb_free(&sb);
  if (applied) request_home_refresh_quick();
  free(j->ids);
  free(j);
  g_bk.done = 1;
  g_import_running = 0;
  return NULL;
}

static void handle_bulk_bg_apply(int fd, http_req_t *r) {
  unsigned char *buf;
  size_t len;
  json_tok_t *t;
  int nt;
  if (g_import_running || folders_busy()) {
    http_drain(fd, r);
    send_error(fd, 409, "Another long job (an import or a bulk change) is running. Please wait until it has finished.");
    return;
  }
  if (read_json(fd, r, 256 * 1024, &buf, &len, &t, &nt)) return;
  char path[420];
  bulk_prep_path(path, sizeof(path));
  struct stat pst;
  if (stat(path, &pst) != 0) {
    free(buf);
    free(t);
    send_error(fd, 409, "Choose a picture first.");
    return;
  }
  char (*ids)[16] = calloc(BULK_MAX_TILES, 16);
  int n = ids ? ids_from_json((const char *)buf, t, nt, json_get((const char *)buf, t, nt, 0, "ids"), ids, BULK_MAX_TILES) : 0;
  int overwrite = json_flag((const char *)buf, t, nt, "overwrite");
  free(buf);
  free(t);
  if (!ids || n == 0) {
    free(ids);
    send_error(fd, 400, "No games were chosen.");
    return;
  }
  /* the drive must not be nearly full (this is checked again before every game while it runs) */
  if (appmeta_free() < 200ULL * 1024 * 1024) {
    free(ids);
    send_error(fd, 409, "The console's drive is almost full. Free some space first.");
    return;
  }
  bkjob_t *j = calloc(1, sizeof(*j));
  if (!j) {
    free(ids);
    send_error(fd, 500, "Out of memory.");
    return;
  }
  j->ids = ids;
  j->n = n;
  j->overwrite = overwrite;
  bulk_backup();
  g_bk.job++;
  g_bk.done = 0;
  g_bk.i = 0;
  g_bk.n = n;
  g_bk.result[0] = '\0';
  g_bk.t0 = time(NULL);
  snprintf(g_bk.phase, sizeof(g_bk.phase), "Starting…");
  g_import_running = 1;
  hh_log("bulk background: %d tile(s) chosen, overwrite=%d", n, overwrite);
  pthread_t th;
  if (create_big_thread(&th, bulk_bg_worker, j) != 0) {
    g_import_running = 0;
    free(ids);
    free(j);
    send_error(fd, 500, "Couldn't start the job.");
    return;
  }
  pthread_detach(th);
  strbuf_t sb;
  sb_init(&sb);
  sb_printf(&sb, "{\"ok\":true,\"job\":%d}", g_bk.job);
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

typedef struct {
  char (*ids)[16];
  int n;
} bkundo_t;

static void *bulk_undo_worker(void *arg) {
  bkundo_t *j = arg;
  hh_t h;
  int back = 0, retry_failed = 0;
  long t0 = bk_now_ms();
  if (hh_open(&h, g_app_db, g_state_db) == 0) {
    folders_hold(1);
    custom_gc_defer(1);
    folders_defer_install(1);
    int fback = 0;
    int *retry = calloc((size_t)(j->n > 0 ? j->n : 1), sizeof(int));
    int nretry = 0;
    for (int i = 0; i < j->n; i++) {
      g_bk.i = i + 1;
      snprintf(g_bk.phase, sizeof(g_bk.phase), "Putting the original backgrounds back… %d of %d", i + 1, j->n);
      if (!strncmp(j->ids[i], "HHFD", 4)) {
        char old[400];
        if (folders_bg_path(j->ids[i], old, sizeof(old)) == 0 && folders_set_bg(&h, j->ids[i], NULL, 0) == 0) {
          back++;
          fback++;
        }
        continue;
      }
      if (sysbg_is(j->ids[i])) {
        char serr[300];
        if (sysbg_custom(j->ids[i])) {
          if (sysbg_reset(j->ids[i], serr, sizeof(serr)) == 0) back++;
          else {
            hh_log("bulk background: %s: the original couldn't be put back: %.200s", j->ids[i], serr);
            if (retry && nretry < j->n) retry[nretry++] = i;
          }
        }
      }
      if (custom_has_bg(&h, j->ids[i])) {
        if (custom_set_bg(&h, j->ids[i], NULL, 0) == 0) back++;
        else {
          hh_log("bulk background: %s: the original couldn't be put back (%.200s)", j->ids[i], h.err);
          if (retry && nretry < j->n && !sysbg_is(j->ids[i])) retry[nretry++] = i;
        }
      }
    }
    /* a tile that failed (the console had the database busy): one more try at the end */
    for (int q = 0; q < nretry; q++) {
      const char *id = j->ids[retry[q]];
      snprintf(g_bk.phase, sizeof(g_bk.phase), "Trying %d tile(s) again…", nretry);
      if (custom_has_bg(&h, id) && custom_set_bg(&h, id, NULL, 0) == 0) {
        back++;
        hh_log("bulk background: %s: put back on the second try", id);
      } else if (custom_has_bg(&h, id)) {
        retry_failed++;
        hh_log("bulk background: %s: still couldn't be put back", id);
      }
    }
    free(retry);
    if (fback) {
      int notreg = folders_install_pending(&h);
      hh_log("bulk background: %d folder(s) registered with one install, %d not registered", fback, notreg);
    }
    folders_defer_install(0);
    custom_gc_defer(0);
    hh_log("bulk background: tiles done, cleaning up shared files");
    custom_shared_gc(&h);
    folders_hold(0);
    hh_close(&h);
  }
  hh_log("bulk background: %d original background(s) put back, %d could not be put back, %ld ms", back, retry_failed, bk_now_ms() - t0);
  snprintf(g_bk.result, sizeof(g_bk.result), "{\"ok\":true,\"undo\":true,\"changed\":%d,\"ms\":%ld}", back, bk_now_ms() - t0);
  if (back) request_home_refresh_quick();
  free(j->ids);
  free(j);
  g_bk.done = 1;
  g_import_running = 0;
  return NULL;
}

static void handle_bulk_bg_undo(int fd, http_req_t *r) {
  unsigned char *buf;
  size_t len;
  json_tok_t *t;
  int nt;
  if (g_import_running || folders_busy()) {
    http_drain(fd, r);
    send_error(fd, 409, "Another long job (an import or a bulk change) is running. Please wait until it has finished.");
    return;
  }
  if (read_json(fd, r, 256 * 1024, &buf, &len, &t, &nt)) return;
  char (*ids)[16] = calloc(BULK_MAX_TILES, 16);
  hh_t h;
  if (!ids || hh_open(&h, g_app_db, g_state_db)) {
    free(buf);
    free(t);
    free(ids);
    send_error(fd, 500, "Couldn't read the home screen database.");
    return;
  }
  int n = json_flag((const char *)buf, t, nt, "all")
              ? custom_bg_ids(&h, ids, BULK_MAX_TILES)
              : ids_from_json((const char *)buf, t, nt, json_get((const char *)buf, t, nt, 0, "ids"), ids, BULK_MAX_TILES);
  if (json_flag((const char *)buf, t, nt, "all") && ids) { /* system tiles with a background of ours */
    n += sysbg_custom_ids(ids + n, BULK_MAX_TILES - n);
  }
  if (json_flag((const char *)buf, t, nt, "all") && ids) { /* folders with a background of ours too */
    char (*fid)[16] = calloc(FOLDER_MAX, 16);
    int fn = fid ? folders_ids(&h, fid, FOLDER_MAX) : 0;
    for (int i = 0; i < fn && n < BULK_MAX_TILES; i++) {
      char old[400];
      if (folders_bg_path(fid[i], old, sizeof(old)) == 0) snprintf(ids[n++], 16, "%s", fid[i]);
    }
    free(fid);
  }
  hh_close(&h);
  free(buf);
  free(t);
  strbuf_t sb;
  sb_init(&sb);
  bkundo_t *j = n ? calloc(1, sizeof(*j)) : NULL;
  if (!n || !j) {
    free(ids);
    free(j);
    sb_puts(&sb, "{\"ok\":true,\"job\":0,\"n\":0,\"changed\":0}");
    send_json(fd, 200, &sb);
    sb_free(&sb);
    return;
  }
  j->ids = ids;
  j->n = n;
  bulk_backup();
  g_bk.job++;
  g_bk.done = 0;
  g_bk.i = 0;
  g_bk.n = n;
  g_bk.result[0] = '\0';
  g_bk.t0 = time(NULL);
  snprintf(g_bk.phase, sizeof(g_bk.phase), "Starting…");
  g_import_running = 1;
  hh_log("bulk background: putting %d original background(s) back", n);
  pthread_t th;
  if (create_big_thread(&th, bulk_undo_worker, j) != 0) {
    g_import_running = 0;
    free(ids);
    free(j);
    sb_free(&sb);
    send_error(fd, 500, "Couldn't start the job.");
    return;
  }
  pthread_detach(th);
  sb_printf(&sb, "{\"ok\":true,\"job\":%d,\"n\":%d}", g_bk.job, n);
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

/* ---- undo everything Home Screen Manager changed (More & troubleshooting) ----
 * Takes back, one by one, only what this tool did: folders, tab moves, order, hidden tiles, pictures,
 * backgrounds and names. The rest of the database is not touched, so games installed or deleted since
 * the first backup stay exactly as the console has them (unlike "Restore original backup"). */
static void bk_step(const char *what, int i, int n) {
  g_bk.i = i;
  g_bk.n = n;
  snprintf(g_bk.phase, sizeof(g_bk.phase), "%s", what);
}

static void *undo_everything_worker(void *arg) {
  (void)arg;
  hh_t h;
  int folders = 0, tabs = 0, order = 0, shown = 0, pics = 0, bgs = 0, names = 0, failed = 0, music = 0, links = 0, avatars = 0, fonts = 0;
  long t0 = bk_now_ms();
  char (*ids)[16] = calloc(BULK_MAX_TILES, 16);
  if (ids && hh_open(&h, g_app_db, g_state_db) == 0) {
    folders_hold(1);
    custom_gc_defer(1);
    sysredirect_extras_off(&h);                                         /* the clean-ups, PS+ / Welcome shown, Welcome values */
    sysredirect_accounts_off(&h);                                       /* offline activations HSM made */
    if (sysredirect_hub_test_on()) sysredirect_hub_test(&h, 0);        /* and the folders' own hub link (the folders go next) */
    int n = folders_ids(&h, ids, BULK_MAX_TILES);
    for (int i = 0; i < n; i++) {
      bk_step("Removing the folders…", i + 1, n);
      if (folders_delete(&h, ids[i]) == 0) folders++;
      else failed++;
    }
    n = tabs_moved_ids(&h, ids, BULK_MAX_TILES);
    for (int i = 0; i < n; i++) {
      bk_step("Putting moved tiles back on their tab…", i + 1, n);
      if (tabs_reset(&h, ids[i]) == 0) tabs++;
      else failed++;
    }
    bk_step("Putting the home screen order back…", 0, 0);
    int had_order = 0;
    sqlite3_stmt *as = NULL;
    if (sqlite3_prepare_v2(h.db, "SELECT count(*) FROM hh.arranged", -1, &as, NULL) == SQLITE_OK) {
      if (sqlite3_step(as) == SQLITE_ROW) had_order = sqlite3_column_int(as, 0) > 0;
      sqlite3_finalize(as);
    }
    if (arrange_clear(&h) == 0) order = had_order;
    else failed++;
    bk_step("Showing hidden tiles again…", 0, 0);
    if (hh_unhide_all(&h, &shown)) failed++;
    n = custom_icon_ids(&h, ids, BULK_MAX_TILES);
    for (int i = 0; i < n; i++) {
      bk_step("Putting the original pictures back…", i + 1, n);
      if (custom_set_icon(&h, ids[i], NULL, 0, 0) == 0) pics++;
      else failed++;
    }
    n = sysicon_custom_ids(ids, BULK_MAX_TILES);
    for (int i = 0; i < n; i++) {
      char serr[300];
      bk_step("Putting the original system tile pictures back…", i + 1, n);
      if (sysicon_reset(ids[i], serr, sizeof(serr)) == 0) pics++;
      else failed++;
    }
    n = custom_bg_ids(&h, ids, BULK_MAX_TILES);
    for (int i = 0; i < n; i++) {
      bk_step("Putting the original backgrounds back…", i + 1, n);
      if (custom_set_bg(&h, ids[i], NULL, 0) == 0) bgs++;
      else failed++;
    }
    n = sysbg_custom_ids(ids, BULK_MAX_TILES);
    for (int i = 0; i < n; i++) {
      char serr[300];
      bk_step("Putting the original system tile backgrounds back…", i + 1, n);
      if (sysbg_reset(ids[i], serr, sizeof(serr)) == 0) bgs++;
      else failed++;
    }
    {
      char rids[8][16];
      int rn = sysredirect_custom_ids(rids, 8);
      for (int i = 0; i < rn; i++) {
        char serr[300];
        bk_step("Putting the original tile links back…", i + 1, rn);
        if (sysredirect_reset(&h, rids[i], serr, sizeof(serr)) == 0) links++;
        else failed++;
      }
    }
    if (sysmusic_custom()) {
      char serr[300], note[300];
      bk_step("Putting the original home screen music back…", 0, 0);
      if (sysmusic_reset(note, sizeof(note), serr, sizeof(serr)) == 0) music = 1;
      else failed++;
    }
    if (font_changed()) {
      char serr[300];
      bk_step("Putting the console's own font back…", 0, 0);
      if (font_restore(serr, sizeof(serr)) == 0) fonts = 1;
      else failed++;
    }
    {
      char aids[16][16];
      int an = avatar_custom_ids(aids, 16);
      for (int i = 0; i < an; i++) {
        char serr[300];
        bk_step("Putting the original profile pictures back…", i + 1, an);
        if (avatar_reset(aids[i], serr, sizeof(serr)) == 0) avatars++;
        else failed++;
      }
      avatar_pool_clear_all();
    }
    n = custom_renamed_ids(&h, ids, BULK_MAX_TILES);
    for (int i = 0; i < n; i++) {
      bk_step("Putting the original names back…", i + 1, n);
      if (custom_set_name(&h, ids[i], NULL) == 0) names++;
      else failed++;
    }
    bk_step("Cleaning up…", 0, 0);
    custom_gc_defer(0);
    custom_shared_gc(&h);
    folders_hold(0);
    hh_close(&h);
  } else {
    failed = 1;
  }
  free(ids);
  hh_log("undo everything: %d folder(s), %d moved tile(s), order %s, %d tile(s) shown, %d picture(s), %d background(s), "
         "%d name(s), font %s, %d failed, %ld ms",
         folders, tabs, order ? "cleared" : "unchanged", shown, pics, bgs, names, fonts ? "restored" : "unchanged", failed, bk_now_ms() - t0);
  snprintf(g_bk.result, sizeof(g_bk.result),
           "{\"ok\":true,\"folders\":%d,\"tabs\":%d,\"order\":%d,\"shown\":%d,\"pics\":%d,\"bgs\":%d,\"names\":%d,"
           "\"music\":%d,\"links\":%d,\"avatars\":%d,\"font\":%d,\"failed\":%d,\"ms\":%ld}",
           folders, tabs, order, shown, pics, bgs, names, music, links, avatars, fonts, failed, bk_now_ms() - t0);
  request_home_refresh_quick();
  g_bk.done = 1;
  g_import_running = 0;
  return NULL;
}

static void handle_undo_everything(int fd, http_req_t *r) {
  http_drain(fd, r);
  if (g_import_running || folders_busy()) {
    send_error(fd, 409, "Another long job (an import or a bulk change) is running. Please wait until it has finished.");
    return;
  }
  bulk_backup();
  g_bk.job++;
  g_bk.done = 0;
  g_bk.i = 0;
  g_bk.n = 0;
  g_bk.result[0] = '\0';
  g_bk.t0 = time(NULL);
  snprintf(g_bk.phase, sizeof(g_bk.phase), "Starting…");
  g_import_running = 1;
  hh_log("undo everything: starting");
  pthread_t th;
  if (create_big_thread(&th, undo_everything_worker, NULL) != 0) {
    g_import_running = 0;
    send_error(fd, 500, "Couldn't start the job.");
    return;
  }
  pthread_detach(th);
  strbuf_t sb;
  sb_init(&sb);
  sb_printf(&sb, "{\"ok\":true,\"job\":%d}", g_bk.job);
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

static void handle_bulk_job(int fd, const char *query) {
  char v[16];
  int job = http_query_get(query, "job", v, sizeof(v)) ? 0 : atoi(v);
  if (job == 0 || job != g_bk.job) {
    send_error(fd, 404, "Unknown job.");
    return;
  }
  strbuf_t sb;
  sb_init(&sb);
  int done = g_bk.done;
  sb_printf(&sb, "{\"ok\":true,\"done\":%s,\"elapsed\":%ld,\"i\":%d,\"n\":%d,\"phase\":", done ? "true" : "false",
            (long)(time(NULL) - g_bk.t0), g_bk.i, g_bk.n);
  sb_json_str(&sb, g_bk.phase);
  if (done) sb_printf(&sb, ",\"result\":%s", g_bk.result[0] ? g_bk.result : "{\"ok\":false}");
  sb_puts(&sb, "}");
  send_json(fd, 200, &sb);
  sb_free(&sb);
}


/* ---- home screen music ----
 * One job at a time, shown through the same job poll as the bulk changes (/api/bulk/job: i of 1000 is the progress). */
typedef struct {
  unsigned char *data;
  size_t len;
  char name[200];
  double volume;
  int upmix;
  int add_only; /* only put the converted song into the list */
} musicjob_t;
static volatile int g_music_cancel;

static int music_progress(void *ctx, double f, const char *what) {
  (void)ctx;
  g_bk.i = (int)(f * 1000);
  g_bk.n = 1000;
  snprintf(g_bk.phase, sizeof(g_bk.phase), "%s", what);
  return g_music_cancel;
}

static void *music_worker(void *arg) {
  musicjob_t *j = arg;
  char err[300] = "";
  int rc = sysmusic_apply(j->data, j->len, j->name, j->volume, j->upmix, j->add_only, music_progress, NULL, err, sizeof(err));
  free(j->data);
  strbuf_t sb;
  sb_init(&sb);
  if (rc == 0) {
    if (!j->add_only) request_home_refresh_quick(); /* the home screen starts the new music when it restarts */
    sb_puts(&sb, "{\"ok\":true,\"added\":");
    sb_puts(&sb, j->add_only ? "true" : "false");
    sb_puts(&sb, ",\"music\":");
    sysmusic_json(&sb);
    sb_puts(&sb, "}");
  } else {
    int cancelled = !strcmp(err, "cancelled");
    sb_printf(&sb, "{\"ok\":false,\"cancelled\":%s,\"error\":", cancelled ? "true" : "false");
    sb_json_str(&sb, cancelled ? "Cancelled. The music was not changed." : err);
    sb_puts(&sb, "}");
  }
  snprintf(g_bk.result, sizeof(g_bk.result), "%s", sb.data ? sb.data : "{\"ok\":false}");
  sb_free(&sb);
  free(j);
  g_bk.done = 1;
  g_import_running = 0;
  return NULL;
}

static void handle_music_get(int fd) {
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"music\":");
  sysmusic_json(&sb);
  sb_puts(&sb, ",\"songs\":");
  sysmusic_songs_json(&sb);
  sb_puts(&sb, "}");
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

static void handle_redirect_get(int fd) {
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    send_error(fd, 500, h.err);
    return;
  }
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"tiles\":");
  sysredirect_json(&h, &sb);
  sb_puts(&sb, ",\"presets\":");
  sysredirect_presets_json(&sb);
  sb_puts(&sb, ",\"accounts\":");
  sysredirect_accounts_json(&h, &sb);
  sb_puts(&sb, "}");
  hh_close(&h);
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

/* reset=1 puts the console's own link back; otherwise url= is the new link */
/* A redirected system tile can show the picture of the game or app it opens ("Also use its picture"). A marker file
 * <data>/redirect/<tile>.pic says the picture came from there, so it is put back when the tile opens something
 * else or gets its own link back (a picture you set yourself on the tile is never touched otherwise). */
static void redirect_pic_path(const char *tid, char *out, size_t n) { snprintf(out, n, "%s/redirect/%s.pic", g_data_dir, tid); }

/* tells the system tile picture code which copy of the picture the console's database points at (that is the one the
 * console reads: on 13.60 /system_ex/rnps/apps/<id>/appdb/default/icon0.png) */
static void sysicon_hint(hh_t *h, const char *tid) {
  sqlite3_stmt *st = NULL;
  if (sqlite3_prepare_v2(h->db, "SELECT icon0Info FROM main.tbl_contentinfo WHERE titleId=?1", -1, &st, NULL) != SQLITE_OK) return;
  sqlite3_bind_text(st, 1, tid, -1, SQLITE_STATIC);
  if (sqlite3_step(st) == SQLITE_ROW && sqlite3_column_text(st, 0)) {
    const char *v = (const char *)sqlite3_column_text(st, 0);
    if (!strstr(v, "/hh_icon0_")) sysicon_use_db_path(tid, v);
  }
  sqlite3_finalize(st);
}

/* 1 if the tile still has a picture path of an earlier build's (a picture file of ours the database points at) */
static int redirect_had_db_pic(hh_t *h, const char *tid) {
  char ids[64][16];
  int n = custom_icon_ids(h, ids, 64);
  for (int i = 0; i < n; i++)
    if (!strcmp(ids[i], tid)) return 1;
  return 0;
}

static void redirect_pic(hh_t *h, const char *tid, const char *url, int want) {
  char mark[400];
  redirect_pic_path(tid, mark, sizeof(mark));
  const char *gid = !strncmp(url, "psgm:play?id=", 13) ? url + 13 : NULL;
  if (want && gid && hh_valid_tid(gid)) {
    char path[600];
    unsigned char *img = NULL;
    size_t len = 0;
    if (hh_icon_path(h, gid, path, sizeof(path)) == 0) {
      FILE *f = fopen(path, "rb");
      if (f) {
        fseek(f, 0, SEEK_END);
        long n = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (n > 0 && n < 32 * 1024 * 1024 && (img = malloc((size_t)n)) && fread(img, 1, (size_t)n, f) == (size_t)n) len = (size_t)n;
        fclose(f);
      }
    }
    char serr[300] = "";
    if (!len) {
      hh_log("redirect %s: the picture of %s couldn't be read (%s), the tile keeps its picture", tid, gid, path[0] ? path : "no picture found");
    } else if (sysicon_is(tid) && (sysicon_hint(h, tid), sysicon_available(tid))) {
      /* a system tile: the picture goes into the tile's own picture file (its original kept), the way a picture is
       * replaced by hand; the database keeps the console's own path, so there is nothing an install can put back */
      if (sysicon_write(tid, img, len, 1, serr, sizeof(serr)) == 0) {
        if (redirect_had_db_pic(h, tid)) custom_set_icon(h, tid, NULL, 0, 0); /* an earlier build's picture path: the console's own back */
        FILE *w = fopen(mark, "w");
        if (w) {
          fprintf(w, "%s\n", gid);
          fclose(w);
        }
        hh_log("redirect %s: the tile shows the picture of %s now, written into its own picture file (%s)", tid, gid, path);
      } else {
        hh_log("redirect %s: the picture of %s couldn't be put on the tile: %s", tid, gid, serr);
      }
    } else if (custom_set_icon(h, tid, img, len, 1) == 0) {
      FILE *w = fopen(mark, "w");
      if (w) {
        fprintf(w, "%s\n", gid);
        fclose(w);
      }
      hh_log("redirect %s: the tile shows the picture of %s now (%s)", tid, gid, path);
    } else {
      hh_log("redirect %s: the picture of %s couldn't be put on the tile: %s", tid, gid, h->err);
    }
    free(img);
    return;
  }
  if (access(mark, F_OK) == 0) { /* the picture came from the app it opened before: the tile's own back */
    char serr[300] = "";
    if (sysicon_is(tid) && sysicon_custom(tid)) {
      if (sysicon_reset(tid, serr, sizeof(serr)) != 0) {
        hh_log("redirect %s: its own picture couldn't be put back: %s", tid, serr);
        return;
      }
      if (!redirect_had_db_pic(h, tid)) {
        unlink(mark);
        hh_log("redirect %s: the tile has its own picture back", tid);
        return;
      }
    }
    if (custom_set_icon(h, tid, NULL, 0, 0) == 0) {
      unlink(mark);
      hh_log("redirect %s: the tile has its own picture back", tid);
    } else {
      hh_log("redirect %s: its own picture couldn't be put back: %s", tid, h->err);
    }
  }
}

static void handle_redirect_set(int fd, const char *query, int reset) {
  char tid[16] = "", url[512] = "", name[128] = "", err[300] = "";
  if (http_query_get(query, "id", tid, sizeof(tid)) || !sysredirect_is(tid)) {
    send_error(fd, 400, "That tile's link can't be changed.");
    return;
  }
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    send_error(fd, 500, h.err);
    return;
  }
  int rc;
  char pic[4] = "";
  if (reset) rc = sysredirect_reset(&h, tid, err, sizeof(err));
  else {
    http_query_get(query, "url", url, sizeof(url));
    http_query_get(query, "name", name, sizeof(name));
    http_query_get(query, "pic", pic, sizeof(pic));
    rc = sysredirect_set(&h, tid, url, name, err, sizeof(err));
  }
  if (rc) {
    hh_close(&h);
    send_error(fd, 409, err);
    return;
  }
  redirect_pic(&h, tid, reset ? "" : url, pic[0] == '1');
  /* the Store clean-up is only allowed together with a link, so "Use the original" turns it off too */
  if (reset && sysredirect_clean_on_tile(tid)) {
    h.err[0] = '\0';
    if (sysredirect_clean_tile(&h, tid, 0)) hh_log("redirect %s: the clean-up couldn't be turned off with the original link (%s)", tid, h.err);
    else hh_log("redirect %s: the clean-up is off too, it only goes with a link", tid);
  }
  /* and PS+ / Welcome shown or not: every user's own value back */
  if (reset && sysredirect_show_ours(tid)) {
    h.err[0] = '\0';
    if (sysredirect_show_reset(&h, tid, NULL)) hh_log("redirect %s: a user's own shown value couldn't be put back (%s)", tid, h.err);
  }
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"tiles\":");
  sysredirect_json(&h, &sb);
  sb_puts(&sb, "}");
  hh_close(&h);
  request_home_refresh_quick(); /* the home screen restarts to show where the tile opens now */
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

/* the clean-up of a tile's background on (on=1) or off; id= the tile (the Store when it is left out) */
static void handle_redirect_clean(int fd, const char *query) {
  char v[4] = "", tid[16] = "NPXS40047";
  http_query_get(query, "on", v, sizeof(v));
  http_query_get(query, "id", tid, sizeof(tid));
  if (!sysredirect_is(tid)) {
    send_error(fd, 400, "That tile can't be cleaned up.");
    return;
  }
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    send_error(fd, 500, h.err);
    return;
  }
  h.err[0] = '\0';
  if (sysredirect_clean_tile(&h, tid, v[0] == '1')) {
    char err[sizeof(h.err)];
    snprintf(err, sizeof(err), "%s", h.err[0] ? h.err : "That didn't work, see the log.");
    hh_close(&h);
    send_error(fd, 409, err);
    return;
  }
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"tiles\":");
  sysredirect_json(&h, &sb);
  sb_puts(&sb, "}");
  hh_close(&h);
  request_home_refresh_quick(); /* from "Apply": the home screen restarts to show it, as for a link */
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

/* Applied with the Apply button, all users in one request: users=<user>:1,<user>:0,...
 * account 0: PS+ / Welcome shown per user (id= the tile); the home screen refreshes once, only if something changed.
 * account 1: offline activation per user (no refresh). */
static void handle_redirect_user(int fd, const char *query, int account) {
  char tid[16] = "", users[400] = "";
  http_query_get(query, "id", tid, sizeof(tid));
  http_query_get(query, "users", users, sizeof(users));
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    send_error(fd, 500, h.err);
    return;
  }
  h.err[0] = '\0';
  int rc = 0, changed = 0;
  char *save = NULL;
  for (char *it = strtok_r(users, ",", &save); it && !rc; it = strtok_r(NULL, ",", &save)) {
    char *c = strchr(it, ':');
    if (!c) continue;
    *c++ = '\0';
    char *want = strchr(c, ':'); /* activation: <user>:1:<Account ID> */
    if (want) *want++ = '\0';
    /* <user>:1 shown, :0 not shown, :o the user's own value back */
    rc = account == 2 ? sysredirect_signin(&h, it, *c == '1')
         : account   ? sysredirect_account(&h, it, *c == '1', want)
                     : sysredirect_show(&h, tid, it, *c == '1' ? 1 : *c == 'o' ? -1 : 0, &changed);
  }
  if (rc) {
    char err[sizeof(h.err)];
    snprintf(err, sizeof(err), "%s", h.err[0] ? h.err : "That didn't work, see the log.");
    hh_close(&h);
    if (changed) request_home_refresh_quick(); /* what was changed before the error still shows */
    send_error(fd, 409, err);
    return;
  }
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"tiles\":");
  sysredirect_json(&h, &sb);
  sb_puts(&sb, ",\"accounts\":");
  sysredirect_accounts_json(&h, &sb);
  sb_puts(&sb, "}");
  hh_close(&h);
  if (changed) request_home_refresh_quick();
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

/* offline activation: Use the original, every user HSM activated gets their own values back */
static void handle_account_reset(int fd) {
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) {
    send_error(fd, 500, h.err);
    return;
  }
  if (sysredirect_accounts_off(&h) < 0) {
    hh_close(&h);
    send_error(fd, 409, "Some users' own values couldn't be put back, see the log.");
    return;
  }
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"tiles\":");
  sysredirect_json(&h, &sb);
  sb_puts(&sb, ",\"accounts\":");
  sysredirect_accounts_json(&h, &sb);
  sb_puts(&sb, "}");
  hh_close(&h);
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

static void handle_usb_audio_list(int fd) {
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"songs\":");
  usbpics_list_audio_json(&sb);
  sb_puts(&sb, "}");
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

/* the song itself, for the preview player */
static void handle_usb_audio(int fd, const char *query) {
  char path[1024];
  if (http_query_get(query, "path", path, sizeof(path)) || !usbpics_valid_audio_path(path)) {
    http_send_text(fd, 404, "text/plain", "no song");
    return;
  }
  const char *ext = strrchr(path, '.');
  const char *type = ext && !strcasecmp(ext, ".wav") ? "audio/wav" : "audio/mpeg";
  if (send_file(fd, path, type, "Cache-Control: no-store\r\n")) http_send_text(fd, 404, "text/plain", "no song");
}

static void handle_music_prepare(int fd, http_req_t *r) {
  if (g_import_running || folders_busy()) {
    http_drain(fd, r);
    send_error(fd, 409, "Another long job (an import or a bulk change) is running. Please wait until it has finished.");
    return;
  }
  char usb[1024] = "", vol[16] = "", name[200] = "", upm[8] = "", add[8] = "";
  http_query_get(r->query, "usb", usb, sizeof(usb));
  http_query_get(r->query, "volume", vol, sizeof(vol));
  http_query_get(r->query, "name", name, sizeof(name));
  http_query_get(r->query, "upmix", upm, sizeof(upm));
  http_query_get(r->query, "add", add, sizeof(add));
  unsigned char *body = NULL;
  size_t len = 0;
  if (usb[0]) {
    http_drain(fd, r);
    if (usbpics_read_audio(usb, &body, &len)) {
      send_error(fd, 404, "That song isn't on the USB drive any more (or is bigger than 100 MB). Plug the drive back in and try again.");
      return;
    }
    if (!name[0]) {
      const char *sl = strrchr(usb, '/');
      snprintf(name, sizeof(name), "%s", sl ? sl + 1 : usb);
    }
  } else {
    int rc = http_read_body(fd, r, &body, &len, USBAUDIO_MAX_BYTES);
    if (rc) {
      send_error(fd, rc == -2 ? 413 : 400, "Send a WAV or MP3 song (up to 100 MB).");
      return;
    }
  }
  musicjob_t *j = calloc(1, sizeof(*j));
  if (!j) {
    free(body);
    send_error(fd, 500, "Out of memory.");
    return;
  }
  j->data = body;
  j->len = len;
  j->volume = vol[0] ? atof(vol) : 0;
  j->upmix = atoi(upm) ? 1 : 0;
  j->add_only = atoi(add) ? 1 : 0;
  snprintf(j->name, sizeof(j->name), "%s", name[0] ? name : "song");
  g_music_cancel = 0;
  g_bk.job++;
  g_bk.done = 0;
  g_bk.i = 0;
  g_bk.n = 1000;
  g_bk.result[0] = '\0';
  g_bk.t0 = time(NULL);
  snprintf(g_bk.phase, sizeof(g_bk.phase), "Starting…");
  g_import_running = 1;
  hh_log("home music: starting (%zu bytes, volume %+.1f dB, %s%s)", len, j->volume, j->upmix ? "all speakers (5.1)" : "front pair only", j->add_only ? ", only to your songs" : "");
  pthread_t th;
  if (create_big_thread(&th, music_worker, j) != 0) {
    g_import_running = 0;
    free(j->data);
    free(j);
    send_error(fd, 500, "Couldn't start the job.");
    return;
  }
  pthread_detach(th);
  strbuf_t sb;
  sb_init(&sb);
  sb_printf(&sb, "{\"ok\":true,\"job\":%d}", g_bk.job);
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

/* ---- profile pictures ---- */

static void handle_avatar_get(int fd) {
  strbuf_t sb;
  sb_init(&sb);
  avatar_json(&sb);
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

static void handle_avatar_picture(int fd, const char *query) {
  char id[24] = "";
  http_query_get(query, "id", id, sizeof(id));
  unsigned char *png = NULL;
  size_t len = 0;
  if (!avatar_valid_id(id) || avatar_current_png(id, &png, &len)) {
    http_send_text(fd, 404, "text/plain", "no picture");
    return;
  }
  http_send(fd, 200, "image/png", png, len, "Cache-Control: no-store\r\n");
  free(png);
}

static void handle_avatar_set(int fd, http_req_t *r) {
  char id[24] = "", usb[512] = "";
  http_query_get(r->query, "id", id, sizeof(id));
  http_query_get(r->query, "usb", usb, sizeof(usb));
  unsigned char *body = NULL;
  size_t len = 0;
  if (usb[0]) {
    http_drain(fd, r);
    if (usbpics_read(usb, &body, &len)) {
      send_error(fd, 404, "That picture isn't on the USB drive any more. Plug the drive back in and try again.");
      return;
    }
  } else {
    int rc = http_read_body(fd, r, &body, &len, USBPIC_MAX_BYTES);
    if (rc) {
      send_error(fd, rc == -2 ? 413 : 400, "Send a PNG, JPG, BMP, GIF or TGA picture (up to 32 MB).");
      return;
    }
  }
  if (g_import_running || folders_busy()) {
    free(body);
    send_error(fd, 409, "Another long job (an import or a bulk change) is running. Please wait until it has finished.");
    return;
  }
  char err[300] = "";
  if (avatar_apply(id, body, len, err, sizeof(err))) {
    free(body);
    send_error(fd, 409, err);
    return;
  }
  free(body);
  request_home_refresh_quick(); /* the home screen shows the new picture when it restarts */
  send_ok(fd, "Profile picture saved.");
}

static void handle_avatar_pool_pic(int fd, const char *query) {
  char id[24] = "", ns[16] = "";
  http_query_get(query, "id", id, sizeof(id));
  http_query_get(query, "n", ns, sizeof(ns));
  unsigned char *png = NULL;
  size_t len = 0;
  if (!avatar_valid_id(id) || avatar_pool_get(id, atoi(ns), &png, &len)) {
    http_send_text(fd, 404, "text/plain", "no picture");
    return;
  }
  http_send(fd, 200, "image/png", png, len, "Cache-Control: no-store\r\n");
  free(png);
}

static void handle_avatar_pool_add(int fd, http_req_t *r) {
  char id[24] = "", usb[512] = "";
  http_query_get(r->query, "id", id, sizeof(id));
  http_query_get(r->query, "usb", usb, sizeof(usb));
  unsigned char *body = NULL;
  size_t len = 0;
  if (usb[0]) {
    http_drain(fd, r);
    if (usbpics_read(usb, &body, &len)) {
      send_error(fd, 404, "That picture isn't on the USB drive any more. Plug the drive back in and try again.");
      return;
    }
  } else {
    int rc = http_read_body(fd, r, &body, &len, USBPIC_MAX_BYTES);
    if (rc) {
      send_error(fd, rc == -2 ? 413 : 400, "Send a PNG, JPG, BMP, GIF or TGA picture (up to 32 MB).");
      return;
    }
  }
  char err[300] = "";
  int rc = avatar_pool_add(id, body, len, err, sizeof(err));
  free(body);
  if (rc) send_error(fd, 409, err);
  else send_ok(fd, "Added to the list.");
}

static void handle_avatar_pool_do(int fd, http_req_t *r, const char *what) {
  char id[24] = "", ns[16] = "", on[8] = "";
  http_query_get(r->query, "id", id, sizeof(id));
  http_query_get(r->query, "n", ns, sizeof(ns));
  http_query_get(r->query, "on", on, sizeof(on));
  http_drain(fd, r);
  if (!avatar_valid_id(id)) {
    send_error(fd, 409, "That isn't a profile folder.");
    return;
  }
  if (!strcmp(what, "remove")) {
    if (avatar_pool_remove(id, atoi(ns))) send_error(fd, 404, "That picture isn't in the list.");
    else send_ok(fd, "Taken out of the list.");
  } else if (!strcmp(what, "auto")) {
    if (avatar_pool_auto_set(id, on[0] == '1')) send_error(fd, 500, "Couldn't save the setting.");
    else if (on[0] != '1') send_ok(fd, "The list is not used any more.");
    else {
      /* "Use this list": take effect at once with a random picture of it, then refresh so it shows */
      char err[300] = "";
      if (g_import_running || folders_busy()) {
        send_error(fd, 409, "Another long job (an import or a bulk change) is running. Please wait until it has finished.");
        return;
      }
      if (avatar_pool_random(id, err, sizeof(err))) {
        avatar_pool_auto_set(id, 0);
        send_error(fd, 409, err);
        return;
      }
          request_home_refresh_quick();
      send_ok(fd, "The list is in use.");
    }
  }
}

static void handle_avatar_reset(int fd, http_req_t *r) {
  char id[24] = "";
  http_query_get(r->query, "id", id, sizeof(id));
  http_drain(fd, r);
  if (g_import_running || folders_busy()) {
    send_error(fd, 409, "Another long job (an import or a bulk change) is running. Please wait until it has finished.");
    return;
  }
  char err[300] = "";
  if (avatar_reset(id, err, sizeof(err))) {
    send_error(fd, 500, err);
    return;
  }
  request_home_refresh_quick();
  send_ok(fd, "The console's own picture is back.");
}

static void handle_music_cancel(int fd, http_req_t *r) {
  http_drain(fd, r);
  g_music_cancel = 1;
  send_ok(fd, "Cancelling…");
}

static void handle_music_use(int fd, http_req_t *r) {
  http_drain(fd, r);
  if (g_import_running || folders_busy()) {
    send_error(fd, 409, "Another long job (an import or a bulk change) is running. Please wait until it has finished.");
    return;
  }
  char id[40] = "", err[300] = "";
  http_query_get(r->query, "id", id, sizeof(id));
  if (sysmusic_use(id, err, sizeof(err))) {
    send_error(fd, 400, err);
    return;
  }
  request_home_refresh_quick();
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"music\":");
  sysmusic_json(&sb);
  sb_puts(&sb, ",\"songs\":");
  sysmusic_songs_json(&sb);
  sb_puts(&sb, "}");
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

static void handle_music_remove(int fd, http_req_t *r) {
  http_drain(fd, r);
  char id[40] = "";
  http_query_get(r->query, "id", id, sizeof(id));
  if (sysmusic_song_remove(id)) {
    send_error(fd, 404, "That song isn't in the list.");
    return;
  }
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"music\":");
  sysmusic_json(&sb);
  sb_puts(&sb, ",\"songs\":");
  sysmusic_songs_json(&sb);
  sb_puts(&sb, "}");
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

static void handle_music_reset(int fd, http_req_t *r) {
  http_drain(fd, r);
  if (g_import_running || folders_busy()) {
    send_error(fd, 409, "Another long job (an import or a bulk change) is running. Please wait until it has finished.");
    return;
  }
  char err[300] = "", note[300] = "";
  if (sysmusic_reset(note, sizeof(note), err, sizeof(err))) {
    send_error(fd, 500, err);
    return;
  }
  request_home_refresh_quick();
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"note\":");
  sb_json_str(&sb, note);
  sb_puts(&sb, ",\"music\":");
  sysmusic_json(&sb);
  sb_puts(&sb, "}");
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

static void handle_client(int fd) {
  struct timeval tv = {5, 0};
  setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
  setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

  http_req_t r;
  if (http_read_request(fd, &r)) return;
  int post = strcmp(r.method, "POST") == 0;
  const char *p = r.path;
  snprintf(g_cur_path, sizeof(g_cur_path), "%s %.200s", r.method, r.path);
  int fsave = post && !strcmp(p, "/api/folders/save");
  int ficon = post && !strcmp(p, "/api/folders/icon");
  int cname = post && !strcmp(p, "/api/custom/name");
  int cicon = post && !strcmp(p, "/api/custom/icon");
  int cbg = post && !strcmp(p, "/api/custom/bg");
  int fbg = post && !strcmp(p, "/api/folders/bg");
  int asave = post && !strcmp(p, "/api/arrange/save");
  int iinspect = post && !strcmp(p, "/api/import/inspect"); /* reads the backup file itself */
  int bulk = post && !strncmp(p, "/api/bulk/", 10);      /* reads its own body */
  int mprep = post && !strcmp(p, "/api/music/prepare");  /* reads the song itself */
  int avset = post && (!strcmp(p, "/api/avatar/set") || !strcmp(p, "/api/avatar/pool_add")); /* reads the picture itself */
  int fontadd = post && !strcmp(p, "/api/fonts/add");  /* reads the font itself */
  int abup = post && (!strcmp(p, "/api/anim/upload") || !strcmp(p, "/api/anim/pic_add")); /* read the video / picture themselves */
  if (mprep) bulk = 1;
  if (!fsave && !ficon && !cname && !cicon && !cbg && !fbg && !asave && !iinspect && !bulk && !avset && !fontadd && !abup) http_drain(fd, &r);

  char sl[8];
  int sn = sys_lang(sl, sizeof(sl));
  if (sn >= 0) { /* the console's language from its system setting (its browser doesn't follow a change) */
    if (strcmp(sl, g_cfg.console_lang)) {
      hh_log("language: the console is set to %s (system setting %d)", sl, sn);
      snprintf(g_cfg.console_lang, sizeof(g_cfg.console_lang), "%s", sl);
      save_settings();
    }
  } else if (r.alang[0] && strstr(r.agent, "PlayStation 5")) { /* the console's browser says which language the console is set to */
    char cl[8];
    lang_of_header(r.alang, cl, sizeof(cl));
    if (!cl[0]) snprintf(cl, sizeof(cl), "en"); /* a language we have no list for: English */
    if (strcmp(cl, g_cfg.console_lang)) {
      hh_log("language: the console is set to %s (its browser says \"%s\")", cl, r.alang);
      snprintf(g_cfg.console_lang, sizeof(g_cfg.console_lang), "%s", cl);
      save_settings();
    }
  }
  if (!strcmp(p, "/i18n.js")) {
    http_send(fd, 200, "application/javascript; charset=utf-8", I18N_JS, I18N_JS_LEN, "Cache-Control: no-cache\r\n");
  } else if (!strcmp(p, "/api/lang")) {
    handle_lang(fd, &r);
  } else if (!strcmp(p, "/") || !strcmp(p, "/index.html")) {
    send_page(fd, WEBUI_HTML, WEBUI_HTML_LEN);
  } else if (!strcmp(p, "/api/ping")) {
    /* nothing but "the server answers": the launcher app asks this before it trusts a port that accepts connections */
    strbuf_t sb;
    sb_init(&sb);
    sb_puts(&sb, "{\"ok\":true}");
    send_json(fd, 200, &sb);
    sb_free(&sb);
  } else if (!strcmp(p, "/api/status")) {
    handle_status(fd);
  } else if (!strncmp(p, "/folder/", 8)) {
    /* log: how the folder page was opened (from the tile or the media hub's Start button: does it differ?) */
    hh_log("folder page: opened %s%s%s, came from: %s, browser: %s", p, r.query[0] ? "?" : "", r.query,
           r.referer[0] ? r.referer : "(not said)", r.agent[0] ? r.agent : "(not said)");
    front_now(); /* the PS5 has just opened this folder */
    g_folder_opened = 1;
    {
      char fid[16] = "";
      size_t k = 0;
      for (const char *q = p + 8; *q && k < sizeof(fid) - 1 && (isalnum((unsigned char)*q)); q++) fid[k++] = *q;
      fid[k] = '\0';
      if (folders_is_folder(fid)) {
        pthread_mutex_lock(&g_cover_open_mx);
        snprintf(g_cover_open, sizeof(g_cover_open), "%s", fid);
        pthread_mutex_unlock(&g_cover_open_mx);
      }
    }
    send_page(fd, FOLDER_HTML, FOLDER_HTML_LEN);
  } else if (!strcmp(p, "/api/folders")) {
    handle_folders(fd);
  } else if (!strcmp(p, "/api/folder")) {
    handle_folder(fd, r.query);
  } else if (!strcmp(p, "/api/folder_preview")) {
    handle_folder_preview(fd, r.query);
  } else if (!strcmp(p, "/api/folder_icon")) {
    handle_folder_icon(fd, r.query);
  } else if (!strcmp(p, "/api/usb_images")) {
    handle_usb_images(fd);
  } else if (!strcmp(p, "/api/usb_pic")) {
    handle_usb_pic(fd, r.query);
  } else if (!strcmp(p, "/api/fonts")) {
    handle_fonts_get(fd);
  } else if (!strcmp(p, "/api/fonts/usb")) {
    handle_fonts_usb(fd);
  } else if (!strcmp(p, "/api/fonts/file")) {
    handle_fonts_file(fd, r.query);
  } else if (!strcmp(p, "/api/avatar")) {
    handle_avatar_get(fd);
  } else if (!strcmp(p, "/api/avatar/picture")) {
    handle_avatar_picture(fd, r.query);
  } else if (!strcmp(p, "/api/avatar/pool_pic")) {
    handle_avatar_pool_pic(fd, r.query);
  } else if (!strcmp(p, "/api/avatar/pool_add")) {
    handle_avatar_pool_add(fd, &r);
  } else if (!strcmp(p, "/api/avatar/pool_remove")) {
    handle_avatar_pool_do(fd, &r, "remove");
  } else if (!strcmp(p, "/api/avatar/auto")) {
    handle_avatar_pool_do(fd, &r, "auto");
  } else if (!strcmp(p, "/api/avatar/set")) {
    handle_avatar_set(fd, &r);
  } else if (!strcmp(p, "/api/avatar/reset")) {
    handle_avatar_reset(fd, &r);
  } else if (!strcmp(p, "/api/music")) {
    handle_music_get(fd);
  } else if (!strcmp(p, "/api/redirect")) {
    handle_redirect_get(fd);
  } else if (!strcmp(p, "/api/redirect/set")) {
    handle_redirect_set(fd, r.query, 0);
  } else if (!strcmp(p, "/api/redirect/reset")) {
    handle_redirect_set(fd, r.query, 1);
  } else if (!strcmp(p, "/api/redirect/clean")) {
    handle_redirect_clean(fd, r.query);
  } else if (!strcmp(p, "/api/redirect/show")) {
    handle_redirect_user(fd, r.query, 0);
  } else if (!strcmp(p, "/api/redirect/account")) {
    handle_redirect_user(fd, r.query, 1);
  } else if (!strcmp(p, "/api/redirect/signin")) {
    handle_redirect_user(fd, r.query, 2);
  } else if (!strcmp(p, "/api/redirect/account_reset")) {
    handle_account_reset(fd);
  } else if (!strcmp(p, "/api/usb_audio_list")) {
    handle_usb_audio_list(fd);
  } else if (!strcmp(p, "/api/usb_audio")) {
    handle_usb_audio(fd, r.query);
  } else if (!strcmp(p, "/api/usb_thumb")) {
    handle_usb_thumb(fd, r.query);
  } else if (!post && !strcmp(p, "/api/anim")) {
    animbg_get(fd);
  } else if (!post && !strcmp(p, "/api/anim/usb_list")) {
    animbg_usb_list(fd);
  } else if (!post && !strcmp(p, "/api/anim/pic_thumb")) {
    animbg_pic_thumb(fd, r.query);
  } else if (!strcmp(p, "/api/list")) {
    handle_list(fd);
  } else if (!strcmp(p, "/api/diag")) {
    handle_diag(fd);
  } else if (!strcmp(p, "/api/log")) {
    handle_log(fd, r.query);
  } else if (!strcmp(p, "/api/icon")) {
    handle_icon(fd, r.query);
  } else if (!strcmp(p, "/api/custom")) {
    handle_custom_get(fd, r.query);
  } else if (!strcmp(p, "/api/custom_bg")) {
    handle_custom_bg_get(fd, r.query);
  } else if (!strcmp(p, "/api/folder_bg")) {
    handle_folder_bg_get(fd, r.query);
  } else if (!strcmp(p, "/api/arrange")) {
    handle_arrange(fd);
  } else if (!strcmp(p, "/api/tabs")) {
    handle_tabs_moved(fd);
  } else if (!strcmp(p, "/api/launch_status")) {
    handle_launch_status(fd, r.query);
  } else if (!strcmp(p, "/api/folders/job")) {
    handle_folder_job(fd, r.query);
  } else if (!strcmp(p, "/api/import/job")) {
    handle_import_job(fd, r.query);
  } else if (!strcmp(p, "/api/bulk/job")) {
    handle_bulk_job(fd, r.query);
  } else if (!post && !strcmp(p, "/api/bulk/prefs")) {
    handle_bulk_prefs_get(fd);
  } else if (!strcmp(p, "/api/bulk/bg/preview")) {
    handle_bulk_bg_preview(fd);
  } else if (!strcmp(p, "/api/import/usb_files")) {
    handle_import_usb_files(fd);
  } else if (!strcmp(p, "/api/export")) {
    handle_export_download(fd);
  } else if (!strcmp(p, "/api/update/status")) {
    handle_update_status(fd);
  } else if (!strcmp(p, "/api/backup")) {
    handle_backup_download(fd);
  } else if (!post && !strncmp(p, "/api/", 5)) {
    send_error(fd, 405, "Use POST for this action.");
  } else if (http_is_cross_origin(&r)) {
    send_error(fd, 403, "Requests from other web sites are not allowed.");
  } else if (!strcmp(p, "/api/anim/upload")) {
    animbg_upload(fd, &r);
  } else if (!strcmp(p, "/api/anim/usb")) {
    animbg_usb(fd, &r);
  } else if (!strcmp(p, "/api/anim/remove")) {
    animbg_remove(fd, &r);
  } else if (!strcmp(p, "/api/anim/apply")) {
    animbg_apply(fd, &r);
  } else if (!strcmp(p, "/api/anim/look")) {
    animbg_look(fd, &r);
  } else if (!strcmp(p, "/api/anim/off")) {
    animbg_off(fd, &r);
  } else if (!strcmp(p, "/api/anim/pic_add")) {
    animbg_pic_add(fd, &r);
  } else if (!strcmp(p, "/api/anim/pic_remove")) {
    animbg_pic_remove(fd, &r);
  } else if (!strcmp(p, "/api/anim/pic_original")) {
    animbg_pic_original(fd, &r);
  } else if (!strcmp(p, "/api/fonts/apply")) {
    handle_fonts_apply(fd, &r, 0);
  } else if (!strcmp(p, "/api/fonts/restore")) {
    handle_fonts_apply(fd, &r, 1);
  } else if (!strcmp(p, "/api/fonts/add")) {
    handle_fonts_add(fd, &r);
  } else if (!strcmp(p, "/api/fonts/remove")) {
    handle_fonts_remove(fd, &r);
  } else if (!strcmp(p, "/api/bulk/info")) {
    handle_bulk_info(fd, &r);
  } else if (!strcmp(p, "/api/bulk/prefs")) {
    handle_bulk_prefs_set(fd, &r);
  } else if (!strcmp(p, "/api/bulk/rename")) {
    handle_bulk_rename(fd, &r);
  } else if (!strcmp(p, "/api/bulk/rename_undo")) {
    handle_bulk_rename_undo(fd, &r);
  } else if (!strcmp(p, "/api/bulk/bg/prepare")) {
    handle_bulk_bg_prepare(fd, &r);
  } else if (!strcmp(p, "/api/bulk/bg/apply")) {
    handle_bulk_bg_apply(fd, &r);
  } else if (!strcmp(p, "/api/bulk/bg/undo")) {
    handle_bulk_bg_undo(fd, &r);
  } else if (!strcmp(p, "/api/music/prepare")) {
    handle_music_prepare(fd, &r);
  } else if (post && !strcmp(p, "/api/music/use")) {
    handle_music_use(fd, &r);
  } else if (post && !strcmp(p, "/api/music/remove")) {
    handle_music_remove(fd, &r);
  } else if (!strcmp(p, "/api/music/cancel")) {
    handle_music_cancel(fd, &r);
  } else if (!strcmp(p, "/api/music/reset")) {
    handle_music_reset(fd, &r);
  } else if (!strcmp(p, "/api/export/usb")) {
    handle_export_usb(fd);
  } else if (!strcmp(p, "/api/import/inspect")) {
    handle_import_inspect(fd, &r);
  } else if (!strcmp(p, "/api/import/apply")) {
    handle_import_apply(fd, r.query);
  } else if (!strcmp(p, "/api/hide")) {
    handle_hide(fd, r.query, 1);
  } else if (!strcmp(p, "/api/unhide")) {
    handle_hide(fd, r.query, 0);
  } else if (!strcmp(p, "/api/update/check")) {
    handle_update_check(fd);
  } else if (fsave) {
    handle_folder_save(fd, &r);
  } else if (ficon) {
    handle_folder_icon_set(fd, &r);
  } else if (cname) {
    handle_custom_name(fd, &r);
  } else if (cicon) {
    handle_custom_icon(fd, &r);
  } else if (cbg) {
    handle_custom_bg(fd, &r);
  } else if (fbg) {
    handle_folder_bg_set(fd, &r);
  } else if (!strcmp(p, "/api/folders/delete")) {
    handle_folder_delete(fd, r.query);
  } else if (post && !strcmp(p, "/api/folders/page")) {
    handle_folder_page(fd, r.query);
  } else if (!strcmp(p, "/api/folders/leave")) {
    handle_folder_leave(fd, r.query);
  } else if (!strcmp(p, "/api/folders/take_out")) {
    handle_folder_take_out(fd, r.query);
  } else if (!strcmp(p, "/api/clientlog")) {
    char msg[300] = "";
    http_query_get(r.query, "msg", msg, sizeof(msg));
    hh_log("menu: %s", msg);
    send_ok(fd, "logged");
  } else if (!strcmp(p, "/api/launch")) {
    handle_launch(fd, r.query);
  } else if (asave) {
    handle_arrange_save(fd, &r);
  } else if (!strcmp(p, "/api/arrange/clear")) {
    handle_arrange_clear(fd);
  } else if (!strcmp(p, "/api/tab")) {
    handle_tab_move(fd, r.query);
  } else if (!strcmp(p, "/api/unhide_all")) {
    handle_unhide_all(fd);
  } else if (!strcmp(p, "/api/settings")) {
    handle_settings(fd, r.query);
  } else if (post && !strcmp(p, "/api/notify_now")) {
    handle_notify_now(fd, r.query);
  } else if (post && !strcmp(p, "/api/undo_everything")) {
    handle_undo_everything(fd, &r);
  } else if (!strcmp(p, "/api/restore")) {
    handle_restore(fd);
  } else if (!strcmp(p, "/api/fw_note/dismiss")) {
    unlink(g_fw_note_path);
    send_ok(fd, "ok");
  } else if (!strcmp(p, "/api/reload_shell")) {
    handle_reload(fd, r.query);
  } else if (!strcmp(p, "/api/open_menu")) {
    handle_open_menu(fd, r.query);
  } else if (!strcmp(p, "/api/quit")) {
    send_ok(fd, "bye");
    g_running = 0;
  } else {
    http_send_text(fd, 404, "text/plain", "Not found");
  }
}

/* ------------------------------------------------------------------------- */
/* startup                                                                   */
/* ------------------------------------------------------------------------- */

/* Asks an already running Home Screen Manager to exit so we can take over the port.
 * Returns 1 if one was running. */
static int stop_previous_instance(void) {
  int s = socket(AF_INET, SOCK_STREAM, 0);
  int found = 0;
  if (s < 0) return 0;
  struct timeval tv = {1, 0};
  setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
  setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
  struct sockaddr_in a;
  memset(&a, 0, sizeof(a));
  a.sin_family = AF_INET;
  a.sin_port = htons(HH_PORT);
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (connect(s, (struct sockaddr *)&a, sizeof(a)) == 0) {
    const char *req = "POST /api/quit HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Length: 0\r\n\r\n";
    send(s, req, strlen(req), 0);
    char sink[256];
    recv(s, sink, sizeof(sink), 0);
    found = 1;
  }
  close(s);
  return found;
}

/* 1 if this is the first start since the console was turned on (that is
 * when Autoload runs payloads). Remembers this boot for the next start. */
static int first_start_since_boot(void) {
  char boot[64] = "", seen[64] = "", path[320];
  if (plat_boot_id(boot, sizeof(boot)) || !boot[0]) return 1;
  snprintf(path, sizeof(path), "%s/last_boot.txt", g_data_dir);
  FILE *f = fopen(path, "r");
  if (f) {
    if (!fgets(seen, sizeof(seen), f)) seen[0] = '\0';
    fclose(f);
    seen[strcspn(seen, "\r\n")] = '\0';
  }
  int first = strcmp(seen, boot) != 0;
  if (first && (f = fopen(path, "w"))) {
    fprintf(f, "%s\n", boot);
    fclose(f);
  }
  return first;
}

static int open_server(void) {
  int s = socket(AF_INET, SOCK_STREAM, 0);
  if (s < 0) return -1;
  int one = 1;
  setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
  struct sockaddr_in a;
  memset(&a, 0, sizeof(a));
  a.sin_family = AF_INET;
  a.sin_port = htons(HH_PORT);
  a.sin_addr.s_addr = htonl(INADDR_ANY);
  for (int tries = 0; tries < 30; tries++) {  /* up to ~3 s for the old instance */
    if (bind(s, (struct sockaddr *)&a, sizeof(a)) == 0 && listen(s, 64) == 0) return s;
    usleep(100000);
  }
  close(s);
  return -1;
}

/* After the console has been in rest mode the program is still there but its listening socket may be dead: the
 * menu and the launcher tile get no answer, and the folders (which need the menu server) stop working, until the
 * program is stopped and started again. So the socket is checked now and then, and opened again when it is dead. */
static int menu_answers(void) {
  int s = socket(AF_INET, SOCK_STREAM, 0);
  if (s < 0) return 1; /* out of sockets: not a reason to touch the server */
  int fl = fcntl(s, F_GETFL, 0);
  fcntl(s, F_SETFL, fl | O_NONBLOCK);
  struct sockaddr_in a;
  memset(&a, 0, sizeof(a));
  a.sin_family = AF_INET;
  a.sin_port = htons(HH_PORT);
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  int ok = 0;
  if (connect(s, (struct sockaddr *)&a, sizeof(a)) == 0) ok = 1;
  else if (errno == EINPROGRESS) {
    struct pollfd p = {s, POLLOUT, 0};
    int err = 0;
    socklen_t el = sizeof(err);
    if (poll(&p, 1, 1500) == 1 && getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &el) == 0 && err == 0) ok = 1;
  }
  close(s);
  return ok;
}

static void reopen_server(int *srv, const char *why) {
  if (*srv >= 0) close(*srv);
  *srv = open_server();
  if (*srv < 0) hh_log("menu server: could not open it again (%s), trying again later", why);
  else hh_log("menu server: opened again (%s)", why);
}

/* Hides again the tiles the PS5 brought back. A game that is running is left
 * alone (when "Show a running game" is on): its tile stays on screen, in front
 * of the folders, so it can be closed from the home row. It is hidden again by
 * the first pass after the game is closed. */
static int running_title(char *out, size_t n) {
  if (!g_cfg.show_running) return -1;
  uint32_t rid = 0;
  if (plat_running_game(out, n, &rid) != 0 || strlen(out) >= 16 || !hh_valid_tid(out)) return -1;
  return 0;
}

static void rehide_now(hh_t *h, int *fixed) { hh_reapply(h, fixed, running_title); }
/* Runs while a folder tile is installed. It only looks (its own read-only connections, nothing is written) and logs how many of
 * the tiles that should be hidden are on screen: before the install, every time that number changes during it, and
 * when it ends. Shows when and why the console shows hidden tiles again, and whether that goes with a slow install. */
/* ---- log only: what is in the install cover (<data>/stage/root and hold), read-only: nothing is moved, deleted or
 * written. Shows what the console leaves there and whether a title that isn't installed any more has a folder there
 * (a deleted game that comes back after an install). A folder something is connected to is not looked into. ---- */
typedef struct {
  int files, listed;
  long long bytes;
  time_t newest;
  strbuf_t list;
} cover_sum_t;

static void cover_walk(const char *dir, size_t base, int depth, cover_sum_t *cs) {
  DIR *d = opendir(dir);
  if (!d) return;
  struct dirent *e;
  while ((e = readdir(d))) {
    if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
    char p[1024];
    snprintf(p, sizeof(p), "%s/%s", dir, e->d_name);
    struct stat st;
    if (lstat(p, &st)) continue;
    const char *rel = strlen(p) > base ? p + base + 1 : p;
    if (S_ISDIR(st.st_mode)) {
      if (plat_is_mount(p)) sb_printf(&cs->list, "%s%s/ (something is connected here, not looked into)", cs->listed++ ? ", " : "", rel);
      else if (depth < 8) cover_walk(p, base, depth + 1, cs);
      continue;
    }
    cs->files++;
    if (S_ISREG(st.st_mode)) cs->bytes += (long long)st.st_size;
    if (st.st_mtime > cs->newest) cs->newest = st.st_mtime;
    if (cs->listed < 12) {
      char when[32];
      strftime(when, sizeof(when), "%m-%d %H:%M", localtime(&st.st_mtime));
      sb_printf(&cs->list, "%s%s (%s%lld bytes, %s)", cs->listed ? ", " : "", rel, S_ISLNK(st.st_mode) ? "a link, " : "", (long long)st.st_size, when);
    } else if (cs->listed == 12) {
      sb_puts(&cs->list, ", ...");
    }
    cs->listed++;
  }
  closedir(d);
}

static int has_tile(hh_t *h, const char *tid) {
  sqlite3_stmt *st = NULL;
  int yes = 0;
  if (sqlite3_prepare_v2(h->db, "SELECT 1 FROM main.tbl_contentinfo WHERE titleId=?1 LIMIT 1", -1, &st, NULL) == SQLITE_OK) {
    sqlite3_bind_text(st, 1, tid, -1, SQLITE_STATIC);
    yes = sqlite3_step(st) == SQLITE_ROW;
    sqlite3_finalize(st);
  }
  return yes;
}

/* one folder of the cover: "<n> file(s), ..." and whether its title is installed; 1 if it isn't */
static int cover_one(hh_t *h, const char *sub, const char *name, char *out, size_t n) {
  char p[700], real[700];
  snprintf(p, sizeof(p), "%s/stage/%s/%s", g_data_dir, sub, name);
  struct stat st;
  if (lstat(p, &st)) {
    snprintf(out, n, "no folder in the cover (%s)", sub);
    return 0;
  }
  if (plat_is_mount(p)) {
    snprintf(out, n, "%s/%s: something is connected here right now, not looked into", sub, name);
    return 0;
  }
  cover_sum_t cs;
  memset(&cs, 0, sizeof(cs));
  sb_init(&cs.list);
  if (S_ISDIR(st.st_mode)) cover_walk(p, strlen(p), 0, &cs);
  snprintf(real, sizeof(real), "%s/%s", g_app_dir, name);
  int in_dir = stat(real, &st) == 0, tile = h ? has_tile(h, name) : -1;
  char when[32] = "-";
  if (cs.newest) strftime(when, sizeof(when), "%m-%d %H:%M", localtime(&cs.newest));
  snprintf(out, n, "%s/%s: %d file(s), %lld bytes, newest %s; installed: folder in the apps folder %s, tile %s%s%s", sub, name, cs.files,
           cs.bytes, when, in_dir ? "yes" : "no", tile < 0 ? "?" : tile ? "yes" : "no", cs.list.data && cs.list.data[0] ? "; files: " : "",
           cs.list.data ? cs.list.data : "");
  sb_free(&cs.list);
  return !in_dir && tile == 0;
}

/* Removes one folder of the cover with everything in it. Never follows a link (a link itself is removed, not what it
 * points to), never goes into a folder something is connected to or that is on another drive: such a folder and the
 * folders above it are left alone. -1 if something was left. */
static int cover_remove(const char *p, dev_t dev, int depth, int *files, long long *bytes) {
  struct stat st;
  if (lstat(p, &st)) return -1;
  if (!S_ISDIR(st.st_mode)) {
    if (unlink(p)) return -1;
    (*files)++;
    if (S_ISREG(st.st_mode)) *bytes += (long long)st.st_size;
    return 0;
  }
  if (st.st_dev != dev || plat_is_mount(p) || depth > 16) return -1;
  DIR *d = opendir(p);
  if (!d) return -1;
  int rc = 0;
  struct dirent *e;
  while ((e = readdir(d))) {
    if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
    char c[1024];
    snprintf(c, sizeof(c), "%s/%s", p, e->d_name);
    if (cover_remove(c, dev, depth + 1, files, bytes)) rc = -1;
  }
  closedir(d);
  if (rc == 0 && rmdir(p)) rc = -1;
  return rc;
}

/* The cover's root/ folders of titles that aren't installed (no folder in the apps folder and no tile): the console's
 * install brings them back on the home screen (a deleted game comes back). Only root/, never hold/ (where a tile's
 * own folder is connected during an install), only while the cover isn't on the apps folder, only folder names that
 * are title ids. Each one is listed in the log first. Returns how many were taken away. */
static int cover_clean(hh_t *h, const char *when, int log_each) {
  if (!h || plat_is_mount(g_app_dir)) return 0;
  char root[500];
  snprintf(root, sizeof(root), "%s/stage/root", g_data_dir);
  struct stat rs;
  if (lstat(root, &rs) || !S_ISDIR(rs.st_mode)) return 0;
  DIR *d = opendir(root);
  if (!d) return 0;
  char names[256][16];
  int n = 0;
  struct dirent *e;
  while ((e = readdir(d)) && n < 256)
    if (strlen(e->d_name) < 16 && hh_valid_tid(e->d_name)) snprintf(names[n++], 16, "%s", e->d_name);
  closedir(d);
  int took = 0;
  for (int i = 0; i < n; i++) {
    char line[4096], p[700];
    if (!cover_one(h, "root", names[i], line, sizeof(line))) continue; /* installed, or something is connected */
    if (log_each) hh_log("install cover %s: %s", when, line);
    snprintf(p, sizeof(p), "%s/%s", root, names[i]);
    int files = 0;
    long long bytes = 0;
    if (cover_remove(p, rs.st_dev, 0, &files, &bytes) == 0) {
      took++;
      hh_log("install cover %s: took away root/%s, its title isn't installed (no folder in the apps folder, no tile): %d file(s), %lld bytes", when, names[i], files, bytes);
    } else {
      hh_log("install cover %s: root/%s couldn't be taken away completely (%d file(s) removed), the rest is left alone", when, names[i], files);
    }
  }
  return took;
}

/* at start-up, after the empty folders were taken away: the folders of titles that aren't installed are taken away */
static void cover_look_startup(void) {
  if (plat_is_mount(g_app_dir)) {
    hh_log("install cover look: skipped, the apps folder is covered right now");
    return;
  }
  hh_t h;
  int have_h = hh_open(&h, g_app_db, g_state_db) == 0;
  int total = 0, notinst = 0;
  static const char *subs[2] = {"root", "hold"};
  for (int s = 0; s < 2; s++) {
    char dir[500];
    snprintf(dir, sizeof(dir), "%s/stage/%s", g_data_dir, subs[s]);
    DIR *d = opendir(dir);
    struct dirent *e;
    while (d && (e = readdir(d))) {
      if (e->d_name[0] == '.') continue;
      char line[4096];
      int not_inst = cover_one(have_h ? &h : NULL, subs[s], e->d_name, line, sizeof(line));
      total++;
      if (not_inst) notinst++;
    }
    if (d) closedir(d);
  }
  if (have_h) {
    int took = cover_clean(&h, "at start-up", 0);
    if (notinst) hh_log("install cover: %d folder(s) in it, %d of titles that aren't installed taken away at start-up", total, took);
    hh_close(&h);
  }
}

/* after an install: a tile that is new in the database (other than the one installed) */
static void cover_look_new_tile(const char *tid) {
  hh_t h;
  if (hh_open(&h, g_app_db, g_state_db)) return;
  char line[4096];
  cover_one(&h, "root", tid, line, sizeof(line));
  hh_log("install watch: new tile %s: %s", tid, line);
  hh_close(&h);
}

/* Called from the install thread itself, before the watch starts and after it has ended. */
/* the game folders in the install cover (<data>/stage/root): " ID ID ... " */
static void cover_names(char *out, size_t n) {
  char root[500];
  snprintf(root, sizeof(root), "%s/stage/root", g_data_dir);
  size_t k = (size_t)snprintf(out, n, " ");
  DIR *d = opendir(root);
  struct dirent *e;
  while (d && (e = readdir(d)))
    if (strlen(e->d_name) < 16 && hh_valid_tid(e->d_name) && k + strlen(e->d_name) + 2 < n) k += (size_t)snprintf(out + k, n - k, "%s ", e->d_name);
  if (d) closedir(d);
}

static void install_tiles_note(const char *tid, int after) {
  static char tiles_before[8192], tiles_after[8192], cover_before[8192];
  static int have_tiles;
  if (!after) {
    hh_t ch; /* before the install: a deleted game's folder in the cover would bring its tile back */
    if (hh_open(&ch, g_app_db, g_state_db) == 0) {
      cover_clean(&ch, "before the install", 0);
      hh_close(&ch);
    }
    have_tiles = hh_tile_ids(g_app_db, tiles_before, sizeof(tiles_before)) == 0;
    cover_names(cover_before, sizeof(cover_before));
    return;
  }
  {
    /* The install of all apps writes a game's files into the cover when its folder isn't there yet, a few seconds
     * per game: this is what makes some folder installs long. Which games it wrote this time: */
    static char cover_after[8192];
    char wrote[600] = "";
    int nw = 0;
    cover_names(cover_after, sizeof(cover_after));
    char tmp[8192];
    snprintf(tmp, sizeof(tmp), "%s", cover_after);
    for (char *sp = NULL, *t = strtok_r(tmp, " ", &sp); t; t = strtok_r(NULL, " ", &sp)) {
      char pat[24];
      snprintf(pat, sizeof(pat), " %s ", t);
      if (strstr(cover_before, pat) || !strcmp(t, tid)) continue;
      nw++;
      size_t l = strlen(wrote);
      if (l + strlen(t) + 6 < sizeof(wrote)) snprintf(wrote + l, sizeof(wrote) - l, "%s%s", l ? " " : "", t);
      else if (!strstr(wrote, " ...")) snprintf(wrote + l, sizeof(wrote) - l, " ...");
    }
    if (nw) hh_log("install %s: the console wrote %d game folder(s) into the cover during the install (the slow part): %s", tid, nw, wrote);
  }
  /* which tiles are new in the home screen database, and which are gone (a deleted tile that comes back shows here) */
  if (have_tiles && hh_tile_ids(g_app_db, tiles_after, sizeof(tiles_after)) == 0) {
    char added[512] = "", gone[512] = "", tmp[8192];
    snprintf(tmp, sizeof(tmp), "%s", tiles_after);
    for (char *sp = NULL, *t = strtok_r(tmp, " ", &sp); t; t = strtok_r(NULL, " ", &sp)) {
      char pat[24];
      snprintf(pat, sizeof(pat), " %s ", t);
      if (strstr(tiles_before, pat)) continue;
      size_t l = strlen(added);
      if (l + strlen(t) + 2 < sizeof(added)) snprintf(added + l, sizeof(added) - l, "%s%s", l ? " " : "", t);
    }
    snprintf(tmp, sizeof(tmp), "%s", tiles_before);
    for (char *sp = NULL, *t = strtok_r(tmp, " ", &sp); t; t = strtok_r(NULL, " ", &sp)) {
      char pat[24];
      snprintf(pat, sizeof(pat), " %s ", t);
      if (strstr(tiles_after, pat)) continue;
      size_t l = strlen(gone);
      if (l + strlen(t) + 2 < sizeof(gone)) snprintf(gone + l, sizeof(gone) - l, "%s%s", l ? " " : "", t);
    }
    hh_log("install watch %s: tiles in the home screen database that were not there before the install: %s", tid, added[0] ? added : "(none)");
    hh_log("install watch %s: tiles that were there before and are gone: %s", tid, gone[0] ? gone : "(none)");
    snprintf(tmp, sizeof(tmp), "%s", added); /* log only: where a tile the console brought back comes from */
    int looked = 0;
    for (char *sp = NULL, *t = strtok_r(tmp, " ", &sp); t && looked < 6; t = strtok_r(NULL, " ", &sp))
      if (strcmp(t, tid)) {
        cover_look_new_tile(t);
        looked++;
      }
  }
  have_tiles = 0;
}

static char g_install_tid[16]; /* the folder whose tile was installed last */
static void install_watch(volatile int *stop, const char *tid) {
  int shown = 0, total = 0, last;
  static char cur[4096], prev[4096], order[4096];
  snprintf(g_install_tid, sizeof(g_install_tid), "%s", tid);
  if (hh_count_wanted_ids(g_app_db, g_state_db, &shown, &total, cur, sizeof(cur)) != 0) return;
  last = shown;
  order[0] = 0;
  snprintf(prev, sizeof(prev), "%s", cur);
  long t0 = bk_now_ms();
  hh_log("install watch %s: before the install %d of %d hidden tile(s) are on screen", tid, shown, total);
  int spin = 0;
  char dstate[400] = "";
  while (!*stop) {
    usleep(250000);
    if (*stop) break;
    if (++spin % 4) continue; /* looks once a second */
    { /* the apps folder as the console sees it: logged when it changes during the install */
      char ds[400];
      plat_app_dir_state(ds, sizeof(ds));
      if (strcmp(ds, dstate)) {
        hh_log("install watch %s: after %ld ms the apps folder shows: %s", tid, bk_now_ms() - t0, ds);
        snprintf(dstate, sizeof(dstate), "%s", ds);
      }
    }
    if (sysredirect_clean_any()) { /* the clean-ups: written again during the install, so the console's redraw at its end shows it */
      hh_t ch;
      if (hh_open(&ch, g_app_db, g_state_db) == 0) {
        sysredirect_clean_keep(&ch);
        hh_close(&ch);
      }
    }
    hh_count_wanted_ids(g_app_db, g_state_db, &shown, &total, cur, sizeof(cur));
    if (shown != last) {
      char came[512] = "";
      /* ids in cur that were not in prev */
      char tmp[4096];
      snprintf(tmp, sizeof(tmp), "%s", cur);
      for (char *sp = NULL, *t = strtok_r(tmp, " ", &sp); t; t = strtok_r(NULL, " ", &sp)) {
        char pat[16];
        snprintf(pat, sizeof(pat), "%s", t);
        if (strstr(prev, pat)) continue;
        size_t l = strlen(came);
        if (l + strlen(t) + 2 < sizeof(came)) snprintf(came + l, sizeof(came) - l, "%s%s", l ? " " : "", t);
        size_t lo = strlen(order);
        if (lo + strlen(t) + 2 < sizeof(order)) snprintf(order + lo, sizeof(order) - lo, "%s%s", lo ? " " : "", t);
      }
      hh_log("install watch %s: after %ld ms %d of %d hidden tile(s) are on screen (was %d); came back: %s", tid, bk_now_ms() - t0,
             shown, total, last, came[0] ? came : "(none new, some went away)");
      if (came[0]) { /* hidden again at once, during the install (the console showed them until a folder was entered) */
        hh_t h;
        int fixed = 0;
        if (hh_open(&h, g_app_db, g_state_db) == 0) {
          rehide_now(&h, &fixed);
          hh_log("install watch %s: hid %d tile(s) again during the install%s", tid, fixed, h.err[0] ? " (" : "");
          if (h.err[0]) hh_log("install watch %s: %s)", tid, h.err);
          hh_close(&h);
          hh_count_wanted_ids(g_app_db, g_state_db, &shown, &total, cur, sizeof(cur));
        } else {
          hh_log("install watch %s: the database couldn't be opened to hide them again", tid);
        }
      }
      last = shown;
      snprintf(prev, sizeof(prev), "%s", cur);
    }
  }
  hh_count_wanted_ids(g_app_db, g_state_db, &shown, &total, cur, sizeof(cur));
  hh_log("install watch %s: the install ended after %ld ms, %d of %d hidden tile(s) are on screen", tid, bk_now_ms() - t0, shown, total);
  hh_log("install watch %s: order they came back: %s", tid, order[0] ? order : "(none)");
}

typedef struct {
  int delay;
  char running[256];
  char msg[sizeof(((settings_t *)0)->start_msg)];
} start_notes_t;

static void send_start_msg(const start_notes_t *sn) {
  if (sn->msg[0]) {
    plat_notify("%s", sn->msg);
    hh_log("startup: your own message was shown");
  }
}

static void *start_notes_thread(void *arg) {
  start_notes_t *sn = arg;
  sleep((unsigned)sn->delay);
  send_start_msg(sn);
  return NULL;
}

static int rehide_after_install(hh_t *h) {
  int fixed = 0;
  /* first the new folder's media hub link (name and Start button) and the pictures, names and backgrounds the install
   * took away (a redirected system tile's picture), so the home screen draws them right away */
  sysredirect_hub_now(h);
  sysredirect_clean_keep(h); /* and the Store clean-up */
  int cfix = 0;
  custom_reapply(h, &cfix);
  if (cfix) hh_log("right after the install: %d picture/name/background value(s) put back", cfix);
  hh_reapply(h, &fixed, running_title);
  /* The install also puts tiles back on the Games tab and into their old places. Do what the background check does a few
   * seconds later at once, so the home screen doesn't draw them wrong and keep that until a folder is entered. */
  int arranged = 0, tabbed = 0, fronted = 0;
  if (g_cfg.folders_first) folders_front_apply(h, &fronted);
  arrange_apply(h, &arranged);
  tabs_apply(h, &tabbed);
  if (arranged || tabbed || fronted)
    hh_log("right after the install: %d tab-moved tile(s) put back, %d arranged, %d kept first", tabbed, arranged, fronted);
  /* A test to make the home screen draw again what the install disturbed (the games that came back, the tile that was
   * moved), without having to enter a folder: the folder that was just installed is opened like the console does. */
  if (g_install_tid[0]) {
    int r = bump_folder_access(h, g_install_tid);
    hh_log("right after the install: folder %s opened like the console does (%d row(s))", g_install_tid, r);
    g_install_tid[0] = 0;
  }
  return fixed;
}

/* The title id of the game that is running right now ("" if none). */
static void game_now(char *out, size_t n) {
  uint32_t rid = 0;
  out[0] = '\0';
  if (plat_running_game(out, n, &rid) != 0 || strlen(out) >= 16 || !hh_valid_tid(out)) out[0] = '\0';
}

static long ms_since(const struct timespec *t0) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (long)((t.tv_sec - t0->tv_sec) * 1000L + (t.tv_nsec - t0->tv_nsec) / 1000000L);
}

/* One round of keeping the home screen right: hide again what the PS5 brought
 * back, put folders, the folder block, the chosen order and tab moves back. */
/* The PS5 writes a game's own name back when you start it. Custom names, pictures and backgrounds are
 * checked when the home screen database has changed, and right after a game closes. */
static volatile int g_force_custom;
static long long g_custom_stamp = -1;
static time_t g_db_activity; /* last time something other than us wrote to the home screen database */
static long long db_stamp(void) {
  struct stat st;
  if (stat(g_app_db, &st) != 0) return -1;
  return (long long)st.st_mtim.tv_sec * 1000000007LL + (long long)st.st_mtim.tv_nsec + (long long)st.st_size;
}
/* Before Home Screen Manager restarts the home screen: wait until app.db has had no writes for 3 seconds and no
 * write is half done (app.db-journal), so the home screen process is never stopped in the middle of writing to its
 * database (two restarts close together, while the console was still writing, came right before the console put
 * back an old copy of its databases). At most 120 seconds, then it restarts anyway. */
static void wait_db_quiet(void) {
  char jr[300];
  snprintf(jr, sizeof(jr), "%s-journal", g_app_db);
  long long last = db_stamp();
  int quiet = 0, waited = 0;
  while (g_running && waited < 120 * 4) {
    usleep(250000);
    waited++;
    long long now = db_stamp();
    if (now != last || access(jr, F_OK) == 0) {
      last = now;
      quiet = 0;
    } else if (++quiet >= 12) {
      break;
    }
  }
  if (waited > 13) hh_log("home screen refresh: waited %d s for the database to be quiet%s", waited / 4, waited >= 120 * 4 ? " (still busy, restarting anyway)" : "");
}
/* The restart waits for a quiet database in a thread of its own, so the regular checks (re-hiding, putting names and
 * pictures back) keep running meanwhile. A restart asked for while one is waiting is covered by that one. */
static volatile int g_restart_waiting;
static void *restart_thread(void *arg) {
  (void)arg;
  wait_db_quiet();
  int rc = shell_restart();
  hh_log("home screen refresh: restarting the home screen process%s", rc ? " (the process wasn't found)" : "");
  g_restart_waiting = 0;
  return NULL;
}
static void restart_when_quiet(void) {
  if (g_restart_waiting) {
    hh_log("home screen refresh: a restart is already waiting for a quiet database, that one covers this change");
    return;
  }
  g_restart_waiting = 1;
  pthread_t th;
  if (hh_thread(&th, restart_thread, NULL, HH_STACK_MID) == 0) {
    pthread_detach(th);
  } else {
    restart_thread(NULL);
  }
}

static void custom_repair(hh_t *h) {
  if (g_import_running || g_refresh_hold) return; /* a bulk run, an import or a refresh is under way: later */
  if (folders_busy()) return; /* a folder is being saved or installed: the console rewrites the database of all apps then, and putting values back at the same time slowed an install from 5 to 103 seconds. The database has changed by the end, so it is all put back right after */
  int force = g_force_custom;
  g_force_custom = 0;
  long long stamp = db_stamp();
  if (!force && stamp == g_custom_stamp) return;
  int fixed = 0;
  if (custom_rows(h) > 0) {
    custom_reapply(h, &fixed);
    if (fixed) hh_log("custom names, pictures and backgrounds: put back %d value(s) the system changed", fixed);
  }
  if (fixed) {
    g_custom_stamp = db_stamp(); /* our own writes are not the console's; one more look follows, in case it wrote meanwhile */
    g_force_custom = 1;
  } else {
    g_custom_stamp = stamp; /* the stamp from before the look: a write by the console while this ran is seen at the next pass */
  }
}

static void watchdog_pass(hh_t *h) {
  if (h->nusers == 0) return;
  /* A folder is being saved or installed: the console is rewriting the database for all apps at that moment, and
     putting values back at the same time made one install take 103 seconds instead of 5. It is all put back
     right after, because the database has changed by then. */
  if (folders_busy()) return;
  sysredirect_reapply(h); /* the redirected system tiles: the Store clean-up and the tile's name (not the link any more) */
  sysredirect_folder_watch(h); /* log: the values of the Games tab folders the console changed */
  int rehidden = 0, folders = 0, arranged = 0;
  if (g_cfg.reapply) rehide_now(h, &rehidden);
  if (db_stamp() != g_custom_stamp) g_db_activity = time(NULL);
  folders_reapply_patient(h, &folders, g_db_activity ? (long)(time(NULL) - g_db_activity) : 1000000L);
  int orphans = 0;
  {
    /* Leftover folder tiles show up after another tool registered games. So look at start-up, again when
     * the database has been busy with someone else and has calmed down, and now and then in any case. This
     * also keeps the few small reads of the databases away from a folder being saved. */
    static time_t sweep_last, sweep_seen, sweep_refresh; /* sweep_refresh: a refresh is waiting since then */
    long calm = 15, every = 600;
    const char *e1 = getenv("HH_SWEEP_QUIET"), *e2 = getenv("HH_SWEEP_EVERY");
    if (e1 && *e1) calm = atol(e1);
    if (e2 && *e2) every = atol(e2);
    time_t now = time(NULL);
    int due = !sweep_last || now - sweep_last >= every ||
              (g_db_activity > sweep_seen && now - g_db_activity >= calm);
    if (due && !folders_busy() && !g_import_running) {
      sweep_last = now;
      sweep_seen = g_db_activity;
      folders_sweep_orphans(h, &orphans);
      if (folders_sweep_tiles_removed() > 0 && !sweep_refresh) { /* a leftover tile was shown: restart so it goes */
        sweep_refresh = now;
        hh_log("leftover folder tiles: the home screen is refreshed once the database is quiet (another tool may still be registering games)");
      }
    }
    /* the refresh for leftover tiles waits like the folder repair: another tool (ps4mount) registering games
     * brings old tiles back while it works; refreshing in the middle of that would disturb it. Once at the end. */
    if (sweep_refresh) {
      long grace = 45, quiet = 30, most = 900;
      const char *e3 = getenv("HH_SWEEP_REFRESH_GRACE"), *e4 = getenv("HH_SWEEP_REFRESH_QUIET");
      if (e3 && *e3) grace = atol(e3);
      if (e4 && *e4) quiet = atol(e4);
      long age = (long)(now - sweep_refresh);
      if (age >= grace && (!g_db_activity || now - g_db_activity >= quiet || age >= most)) {
        sweep_refresh = 0;
        request_home_refresh();
      }
    }
  }
  int fronted = 0;
  if (g_cfg.folders_first) folders_front_apply(h, &fronted);
  arrange_apply(h, &arranged);
  int tabbed = 0;
  tabs_apply(h, &tabbed);
  custom_repair(h);
  if (rehidden || folders || arranged || tabbed || fronted || orphans)
    hh_log("auto re-hide: %d tile(s), %d folder(s), %d arranged, %d tab-moved, %d kept first — the home screen heals itself",
           rehidden, folders, arranged, tabbed, fronted);
}

/* The system makes a tile visible again after its game is played, which
 * un-hides games that are inside folders (and anything else on the hide
 * list), cluttering the home screen until Home Screen Manager runs again. While Home
 * Hider is running, this thread re-hides them by itself every few seconds,
 * and keeps folders and the chosen order in place, so the home screen heals
 * without re-running the payload.
 *
 * The home screen reads the database again some moments after a game is
 * closed, so the fix has to be in by then. The thread therefore looks at the
 * running game four times a second, and the moment a game is gone it checks
 * everything straight away. The PS5 writes its own update for the game a
 * second or two after it closed (it shows the tile again), and the home screen
 * takes that write, not our fix before it. So for the next few seconds the
 * closed game's tile is watched closely and hidden again the instant it
 * comes back, and everything is checked again a few times. */
/* The menu server handles one request at a time. If a request never ends, the menu and the launcher app freeze.
 * This thread writes to the log when the server has not come round for 20 seconds, with the request it is stuck in. */
static volatile time_t g_loop_beat;
static void *stall_monitor(void *arg) {
  (void)arg;
  int stuck = 0;
  while (g_running) {
    sleep(5);
    time_t now = time(NULL);
    long idle = g_loop_beat ? (long)(now - g_loop_beat) : 0;
    if (idle >= 20 && !stuck) {
      stuck = 1;
      hh_log("menu server: stuck for %ld s in the request \"%s\" (nothing else can be answered meanwhile)", idle, g_cur_path);
    } else if (idle < 20 && stuck) {
      stuck = 0;
      hh_log("menu server: answers again");
    }
  }
  return NULL;
}

/* Profile picture list: with a timer set, a trigger (a folder opened, a game started, the browser closed) picks
 * another picture only once the timer has run out since the last pick. Without a timer a game start and the
 * browser closing pick one as before. */
static int av_due(time_t last) {
  if (g_cfg.avatar_every <= 0) return 1;
  const char *u = getenv("HH_TIMER_UNIT_S"); /* tests: seconds in a timer "minute" */
  time_t unit = u && atoi(u) > 0 ? (time_t)atoi(u) : 60;
  return time(NULL) - last >= (time_t)g_cfg.avatar_every * unit;
}

static void *rehide_watchdog(void *arg) {
  (void)arg;
  char prev[32];
  game_now(prev, sizeof(prev));
  char mini_prev[64] = "";
  time_t av_last = time(NULL);
  while (g_running) {
    int closed = 0, refresh = 0;
    char closed_tid[32] = "";
    for (int t = 0; t < 6000 && g_running; t += 250) {
      usleep(250000);
      char now[32];
      game_now(now, sizeof(now));
      { /* which small app (the web browser is one) the system says is open; when it closes, the users with a list get another picture (nothing is written to the log) */
        char mt[48] = "", mnow[64] = "";
        uint32_t mid = 0;
        if (plat_running_mini(mt, sizeof(mt), &mid) == 0) snprintf(mnow, sizeof(mnow), "%s (app id %08x)", mt[0] ? mt : "unknown title", mid);
        if (strcmp(mnow, mini_prev)) {
          hh_log("open now: small app %s (before: %s), game %s", mnow[0] ? mnow : "none", mini_prev[0] ? mini_prev : "none", now[0] ? now : "none");
          if (!mnow[0] && av_due(av_last)) {
            avatar_rotate_all(); /* back from the browser: the users with a list get another picture */
            av_last = time(NULL);
          }
          snprintf(mini_prev, sizeof(mini_prev), "%s", mnow);
        }
      }
      if (prev[0] && !now[0]) {
        hh_log("%s is closed: checking the home screen right away", prev);
        g_force_custom = 1;
        snprintf(closed_tid, sizeof(closed_tid), "%s", prev);
        closed = 1;
      }
      { /* folder covers with random games: a folder opened, or a game started (each folder's own timer decides) */
        char opened_f[16];
        pthread_mutex_lock(&g_cover_open_mx);
        snprintf(opened_f, sizeof(opened_f), "%s", g_cover_open);
        g_cover_open[0] = '\0';
        pthread_mutex_unlock(&g_cover_open_mx);
        int started = !prev[0] && now[0] && strcmp(now, "PPSA97979");
        if ((opened_f[0] || started) && !g_import_running) {
          const char *u = getenv("HH_TIMER_UNIT_S");
          int unit = u && atoi(u) > 0 ? atoi(u) : 60;
          hh_t hc;
          if (hh_open(&hc, g_app_db, g_state_db) == 0) {
            if (opened_f[0]) folders_cover_event(&hc, opened_f, 1, unit);
            if (started) folders_cover_event(&hc, NULL, 2, unit);
            hh_close(&hc);
          }
        }
      }
      if ((prev[0] && !now[0]) || (!prev[0] && now[0] && strcmp(now, "PPSA97979")) || g_folder_opened)
        animbg_pic_moment(); /* Animated Backgrounds: the random effect's and the random wallpaper's timers */
      if (!prev[0] && now[0] && strcmp(now, "PPSA97979") && av_due(av_last)) {
        /* a game starts: the users with a list get another picture now. The console reads the picture again when the home
         * screen comes back (the PlayStation button, or the game closing), the way it does after Prospero Manager's change. */
        avatar_rotate_all();
        av_last = time(NULL);
      }
      { /* the timer: once it has run out, the next folder that is opened gets the users with a list another picture (the
         * console shows it when the home screen comes back). HSM serves the folder page itself, so it always sees that. */
        int opened = g_folder_opened;
        g_folder_opened = 0;
        if (opened && g_cfg.avatar_every > 0 && av_due(av_last)) {
          av_last = time(NULL);
          hh_log("profile picture: the timer (%d min) has run out and a folder was opened: another picture for the users with a list",
                 g_cfg.avatar_every);
          avatar_rotate_all();
        }
      }
      snprintf(prev, sizeof(prev), "%s", now);
      if (g_refresh_request) refresh = 1; /* a folder was created or changed */
      static time_t quick_last;
      if (db_stamp() != g_custom_stamp) g_db_activity = time(NULL);
      if (!g_import_running && !g_refresh_request && time(NULL) != quick_last && db_stamp() != g_custom_stamp) {
        quick_last = time(NULL); /* at most once a second, so a busy database never costs a game any speed */
        /* the PS5 wrote to the database (for example a game's own name when it starts): put custom
         * names, pictures and backgrounds back now, not at the next 6 second pass */
        hh_t hq;
        if (hh_open(&hq, g_app_db, g_state_db) == 0) {
          custom_repair(&hq);
          hh_close(&hq);
        }
      }
      if (closed || refresh) break;
    }
    if (!g_running) break;
    if (refresh && g_refresh_quick && !closed) {
      /* A bulk run is finished: restart the home screen at once. Nothing here opens the database (a
       * lock held by the console could make that wait for up to 10 seconds); the normal checks run
       * again right after the restart. */
      if (g_cfg.hold_refresh) { /* several changes first: the button restarts the home screen */
        g_refresh_quick = 0;
        g_refresh_full = 0;
        g_refresh_request = 0;
        g_hold_pending = 1;
        save_settings();
        hh_log("home screen refresh: held back (several changes first), the button restarts it");
        continue;
      }
      g_refresh_hold = 1;
      g_refresh_quick = 0;
      g_refresh_full = 0;
      g_refresh_request = 0;
      hh_log("home screen refresh: the change is done, restarting right away");
      restart_when_quiet(); /* in its own thread: the regular checks keep running while it waits */
      g_refresh_hold = 0;
      continue;
    }
    hh_t h;
    if (hh_open(&h, g_app_db, g_state_db) != 0) continue;
    g_refresh_hold = refresh; /* a refresh comes first: the repair of custom names waits for it */
    watchdog_pass(&h);
    if (closed) {
      hh_state_t st;
      int watch = g_cfg.reapply && h.nusers > 0 && hh_get_state(&h, closed_tid, &st) == 0 && st.wanted;
      struct timespec t0;
      clock_gettime(CLOCK_MONOTONIC, &t0);
      for (int i = 1; i <= 200 && g_running; i++) { /* 5 seconds, in steps of 25 ms */
        usleep(25000);
        char now[32];
        game_now(now, sizeof(now));
        if (now[0]) break; /* a game is running again: back to the normal rhythm */
        if (watch && hh_get_state(&h, closed_tid, &st) == 0 && st.present && (st.visible || st.in_myhome)) {
          long seen = ms_since(&t0);
          int rc = hh_hide(&h, closed_tid);
          hh_log("show running: the PS5 showed %s again %ld ms after the close; hidden again within %ld ms%s",
                 closed_tid, seen, ms_since(&t0) - seen, rc ? " (failed)" : "");
        }
        if (i % 60 == 0) watchdog_pass(&h); /* and everything again at 1.5 s, 3 s and 4.5 s */
      }
    }
    if (refresh) {
      /* A folder was created or really changed. The console shuffles tiles while it works and
       * may write a little after it is done, so: put the tile positions right, wait, put them
       * right again, and only then restart the home screen, so that it reads the right layout. */
      int quick = g_refresh_quick;
      g_refresh_quick = 0;
      g_refresh_full = 0;
      g_refresh_request = 0;
      if (quick) {
        hh_log("home screen refresh: the change is done, restarting right away");
      } else {
        hh_log("home screen refresh: the folder change is done, putting the tile positions right first");
        int watch = g_refresh_watch;
        g_refresh_watch = 0;
        if (watch) folders_log_delete_state(&h, "at the start");
        for (int i = 0; i < 8 && g_running; i++) usleep(250000);
        if (watch) folders_log_delete_state(&h, "2 s later");
        watchdog_pass(&h);
        if (!folders_busy() && !g_import_running) { /* a deleted folder's tile can still be in the database: take it away now, so that one restart is enough */
          int left = 0;
          folders_sweep_orphans(&h, &left);
          if (left) {
            hh_log("home screen refresh: %d leftover folder tile(s) taken away before the restart", left);
            folders_sweep_tiles_removed();
          }
        }
        if (watch) folders_log_delete_state(&h, "after the clean-up");
      }
      hh_close(&h);
      if (g_cfg.hold_refresh) { /* the positions are right; only the restart waits for the button */
        g_hold_pending = 1;
        save_settings();
        hh_log("home screen refresh: tile positions put right, the restart is held back (several changes first)");
        g_refresh_hold = 0;
        continue;
      }
      restart_when_quiet(); /* in its own thread: the regular checks keep running while it waits */
      g_refresh_hold = 0;
      continue;
    }
    g_refresh_hold = 0;
    hh_close(&h);
  }
  return NULL;
}

/* After asking an older copy to quit: wait (up to 3 seconds) until it no longer answers,
 * so that its data folder isn't being written while it is moved or opened. */
static void wait_previous_instance_gone(void) {
  for (int i = 0; i < 30; i++) {
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) return;
    struct timeval tv = {0, 200000};
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    struct sockaddr_in a;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons(HH_PORT);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int up = connect(s, (struct sockaddr *)&a, sizeof(a)) == 0;
    close(s);
    if (!up) return;
    usleep(100000);
  }
}

/* The very first thing a start does: one line in a small file, so that after a console sleep it is clear whether
 * the program was started at all (this runs before anything that could stop it). The last few lines are copied
 * into the log once that exists. */
#ifdef HH_HOST
static volatile sig_atomic_t g_test_drop; /* tests: 1 = close the listening socket, 2 = swap it for one nobody can reach */
static void test_drop_handler(int sig) { g_test_drop = (sig == SIGUSR1) ? 1 : 2; }
#endif
static char g_launch_path[320] = "";
static int g_launch_written;
#ifndef HH_HOST
static int g_session_rc = 0, g_session_errno = 0;
#endif
/* Adds this start to the file at `path` (the last 6 starts are kept). Returns 1 if it could be written. */
static int launch_note_to(const char *path) {
  snprintf(g_launch_path, sizeof(g_launch_path), "%s", path);
  char keep[6][80];
  int n = 0;
  FILE *f = fopen(g_launch_path, "r");
  if (f) {
    char line[80];
    while (fgets(line, sizeof(line), f)) {
      line[strcspn(line, "\r\n")] = '\0';
      if (n == 5) {
        memmove(keep[0], keep[1], 4 * sizeof(keep[0]));
        n = 4;
      }
      snprintf(keep[n++], sizeof(keep[0]), "%s", line);
    }
    fclose(f);
  }
  f = fopen(g_launch_path, "w");
  if (!f) return 0;
  for (int i = 0; i < n; i++) fprintf(f, "%s\n", keep[i]);
  fprintf(f, "%lld pid %d\n", (long long)time(NULL), (int)getpid());
  fclose(f);
  return 1;
}

/* The very first thing a start does. The file lives in the data folder; when that folder isn't there yet (it may
 * still have to be moved from the old name, which must not be pre-empted by creating it) the line is written as
 * soon as the folder is ready (see launch_note_late). */
static void launch_note(void) {
  const char *early = "/data/homescreenmanager/hsm_launch.txt";
#ifdef HH_HOST
  early = (getenv("HH_LAUNCH_FILE") && getenv("HH_LAUNCH_FILE")[0]) ? getenv("HH_LAUNCH_FILE") : NULL;
  if (!early) return;
#else
  if (access("/data/homescreenmanager", F_OK) != 0) return;
#endif
  g_launch_written = launch_note_to(early);
}

static void launch_note_late(void) {
  char path[320];
  snprintf(path, sizeof(path), "%s/hsm_launch.txt", g_data_dir);
  if (!g_launch_written) g_launch_written = launch_note_to(path);
#ifndef HH_HOST
  /* where these two files were kept before they moved into the data folder */
  unlink("/data/hsm_launch.txt");
  unlink("/data/hsm_launcher.txt");
#endif
}

static void launch_note_log(void) {
  FILE *f = fopen(g_launch_path, "r");
  if (!f) return;
  char line[80], all[400] = "";
  while (fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n")] = '\0';
    if (all[0]) strncat(all, ", ", sizeof(all) - strlen(all) - 1);
    strncat(all, line, sizeof(all) - strlen(all) - 1);
  }
  fclose(f);
  hh_log("startup: recent launches (time pid): %s", all);
}

int main(void) {
  launch_note();
#ifdef HH_HOST
  signal(SIGUSR1, test_drop_handler);
  signal(SIGUSR2, test_drop_handler);
#endif
#ifndef HH_HOST
  /* Its own session and process group, away from the app or loader that started it: when that app ends (or
   * crashes), what the console cleans up for it should not take this program along. Fails harmlessly when the
   * program already leads a group; the result goes into the log. */
  g_session_rc = (int)setsid();
  g_session_errno = errno;
#endif
  signal(SIGPIPE, SIG_IGN);
  plat_init();
  plat_set_process_name("HomeScreenManager");
  int was_running = stop_previous_instance(); /* first: the data folder may be moved next */
  if (was_running) wait_previous_instance_gone();
  setup_paths();
  launch_note_late();
  load_settings();
  {
    backup_cfg_t bcfg = {g_data_dir, HH_VERSION};
    backup_init(&bcfg);
  }
  {
    char lp[320];
    snprintf(lp, sizeof(lp), "%s/log.txt", g_data_dir);
    hh_log_init(lp);
    /* the libraries HSM loads itself, before any thread runs (a load that hangs on some firmware stops every
     * thread); their log lines come at their usual place further down */
    plat_preload_libs();
    g_shell_ok = plat_shell_init(g_shell_note, sizeof(g_shell_note)) == 0;
    int masked = hh_log_clean_files(); /* lines of 2.5 and earlier: no profile names or full account IDs in the log */
    hh_log("Home Screen Manager %s starting", HH_VERSION);
    if (masked) hh_log("log: profile names and account IDs hidden in %d older line(s)", masked);
    launch_note_log();
#ifndef HH_HOST
    if (g_session_rc == -1) hh_log("startup: own session: not started (%s), the program stays in its parent's group", strerror(g_session_errno));
    else hh_log("startup: own session: started (session %d)", g_session_rc);
#endif
    if (g_data_note[0]) hh_log("%s", g_data_note);
  }
  /* A marker that says the program is running, refreshed every 30 s and removed on a clean stop. If it is still
   * there at the next start, the last run was ended from outside (the console going to rest mode, a crash...). */
  snprintf(g_alive_path, sizeof(g_alive_path), "%s/running.txt", g_data_dir);
  snprintf(g_exit_path, sizeof(g_exit_path), "%s/lastexit.txt", g_data_dir);
  {
    FILE *ef = fopen(g_exit_path, "r");
    if (ef) {
      char line[1400] = ""; /* "sig 11, at 0x…, touching 0x…, main at 0x…, stack 0x…", the context and stack words */
      if (fgets(line, sizeof(line), ef)) {
        line[strcspn(line, "\r\n")] = 0;
        hh_log("startup: the last run was ended by a signal (%s; 11 = crash, 15 = asked to stop, 1 = hang up)", line);
        for (int k = 0; k < 2 && fgets(line, sizeof(line), ef); k++) {
          line[strcspn(line, "\r\n")] = 0;
          hh_log("startup: %s", line);
        }
        if (strstr(line, " 0x")) hh_log("startup: the crash place above can be found with the HomeScreenManager.elf of this version");
      }
      fclose(ef);
      unlink(g_exit_path);
    }
  }
#ifndef HH_HOST
  {
    static const int sigs[] = {SIGSEGV, SIGBUS, SIGABRT, SIGILL, SIGFPE, SIGTERM, SIGHUP};
    /* A signal that was started as "ignored" stays ignored: the loader that starts a payload may leave hang-up and
       terminate ignored, and a handler that ends the program would then kill it as soon as the app that sent it
       closes (the launcher tile does exactly that). */
    char ignored[64] = "";
    for (unsigned i = 0; i < sizeof(sigs) / sizeof(sigs[0]); i++) {
      struct sigaction cur;
      if (sigaction(sigs[i], NULL, &cur) == 0 && cur.sa_handler == SIG_IGN) {
        size_t l = strlen(ignored);
        snprintf(ignored + l, sizeof(ignored) - l, "%s%d", l ? "," : "", sigs[i]);
        continue;
      }
      struct sigaction sa;
      memset(&sa, 0, sizeof(sa));
      sa.sa_sigaction = exit_signal_handler;
      sa.sa_flags = SA_SIGINFO;
      sigemptyset(&sa.sa_mask);
      sigaction(sigs[i], &sa, NULL);
    }
    if (ignored[0]) hh_log("startup: signals started as ignored, left that way: %s", ignored);
  }
#endif
  {
    FILE *af = fopen(g_alive_path, "r");
    long long last = 0;
    if (af) {
      if (fscanf(af, "%lld", &last) != 1) last = 0;
      fclose(af);
      char when[40] = "an unknown time";
      time_t lt = (time_t)last;
      if (last > 0) strftime(when, sizeof(when), "%m-%d %H:%M:%S", localtime(&lt));
      hh_log("startup: the last run did not stop cleanly (it was last seen running at %s): the console was probably put to rest mode or restarted, or it was stopped from outside", when);
    }
    alive_touch();
  }
  {
    char tc[320], pics[320];
    snprintf(tc, sizeof(tc), "%s/thumbs", g_data_dir);
    snprintf(pics, sizeof(pics), "%s/pictures", g_data_dir);
    usbpics_init(g_usb_fmt, tc, pics);
  }
  folders_cfg_t fcfg = {g_data_dir, g_app_dir, HH_PORT};
  folders_init(&fcfg);
  folders_set_appmeta_dir(g_appmeta_dir);
  folders_set_rehide(rehide_after_install);
  folders_set_install_watch(install_watch);
  folders_set_install_tiles(install_tiles_note);
  folders_set_db_path(g_app_db);
  {
    char sd[320];
    snprintf(sd, sizeof(sd), "%s/stage", g_data_dir);
    plat_set_stage_dir(sd);
    plat_unmask_leftover();
    plat_stage_cleanup();
    cover_look_startup(); /* log only */
  }
  { /* the profile folder, font, database and background looks are gone: take away the files they left */
    static const char *gone[] = {"profile_probe.txt", "font_probe.txt", "database_probe.txt", "background_probe.txt", "tile_probe.txt"};
    for (size_t gi = 0; gi < sizeof(gone) / sizeof(gone[0]); gi++) {
      char old[400];
      snprintf(old, sizeof(old), "%s/%s", g_data_dir, gone[gi]);
      unlink(old);
    }
  }
  {
    hh_t lh;
    if (hh_open(&lh, g_app_db, g_state_db) == 0) {
      folders_log_leftovers(&lh, "start-up");
      hh_close(&lh);
    }
  }
  launch_cfg_t lcfg = {g_app_dir, g_appmeta_dir};
  launch_init(&lcfg);
  custom_cfg_t ccfg = {g_data_dir, g_appmeta_dir};
  custom_init(&ccfg);
  sysbg_init(g_data_dir, getenv("HH_VSH_ASSET"));
  sysicon_init(g_data_dir, getenv("HH_RNPS_LIVE"), getenv("HH_RNPS_SHIPPED"));
  sysmusic_init(g_data_dir, getenv("HH_VSH_ASSET"));
  avatar_init(g_data_dir, getenv("HH_PROFILE_ROOT"));
  animbg_init(g_data_dir);
  animbg_set_appmeta(g_appmeta_dir);
  avatar_rotate_all(); /* a new start: another picture for the users who have a list */
  if (g_cfg.music_random) {
    char nm[200];
    int r = sysmusic_use_random(nm, sizeof(nm));
    if (r == 1) hh_log("home music: random song written at start-up: %s (no restart; it plays when the home screen loads the file)", nm);
    else if (r == 0) hh_log("home music: random song at start-up: nothing to do (fewer than two kept songs)");
  }
  {
    const char *ai = "/system_data/priv/mms/appinfo.db";
#ifdef HH_HOST
    if (getenv("HH_APPINFO_DB")) ai = getenv("HH_APPINFO_DB");
#endif
    sysredirect_init(g_data_dir, ai);
    compare_saves(ai); /* read-only, once: for the "unknown" titles of saves of games in folders */
    { /* read-only, once, on its own: where an old copy of a folder tile is kept */
      pthread_t ot;
      if (hh_thread(&ot, old_folder_look_thread, NULL, HH_STACK_MID) == 0) pthread_detach(ot);
    }
    {
      hh_t ch;
      if (hh_open(&ch, g_app_db, g_state_db) == 0) {
        folders_cover_event(&ch, NULL, 0, 60); /* a folder cover that shows a game no longer installed is drawn again */
        hh_close(&ch);
      }
    }
    font_init(g_data_dir);
    fw_check(g_data_dir);
  }
  /* safety copies of the home screen database */
  char err[256] = "";
  if (!file_exists(g_backup_orig) && hh_copy_db(g_app_db, g_backup_orig, err, sizeof(err)))
    plat_notify(nt("Home Screen Manager: backup failed (%s)"), err);
  hh_copy_db(g_app_db, g_backup_launch, err, sizeof(err));

  {
    hh_t h;
    if (hh_open(&h, g_app_db, g_state_db) == 0) {
      /* older versions let these be hidden although it has no effect */
      hh_release_locked(&h, &g_released);
      if (g_cfg.reapply) rehide_now(&h, &g_reapplied);
      snprintf(g_reapplied_ids, sizeof(g_reapplied_ids), "%s", g_reapplied ? hh_last_rehid() : "");
      folders_reapply(&h, &g_folders_fixed); /* folder tiles always come back */
      folders_clear_stale_bg(&h);            /* and a folder without a background has no leftover entry */
      if (g_cfg.folders_first) { int ff = 0; folders_front_apply(&h, &ff); } /* in the first spots */
      custom_reapply(&h, &g_custom_fixed);   /* and so do new names and pictures */
      sysredirect_startup(&h);               /* and where the system tiles open */
      arrange_apply(&h, &g_arrange_fixed);   /* and the chosen home-screen order */
      { int tf = 0; tabs_apply(&h, &tf); }   /* and tiles moved to the other tab */
      hh_log("startup: users=%d reapplied=%d%s%s%s folders_fixed=%d custom_fixed=%d arrange_fixed=%d",
             h.nusers, g_reapplied, g_reapplied_ids[0] ? " (" : "", g_reapplied_ids, g_reapplied_ids[0] ? ")" : "", g_folders_fixed,
             g_custom_fixed, g_arrange_fixed);
      hh_close(&h);
    }
  }

  upd_config_t ucfg = {g_github_api};
  upd_init(&ucfg);
  upd_set_repo(g_cfg.repo);

  int srv = open_server();
  if (srv < 0) {
    hh_log("startup: port %d is busy, stopping", HH_PORT);
    plat_notify(nt("Home Screen Manager: port %d is busy.\nRestart the PS5 and try again."), HH_PORT);
    return 1;
  }

  hh_log("startup: the menu server is listening on port %d", HH_PORT);
  {
    char sl[8];
    int sn = sys_lang(sl, sizeof(sl));
    if (sn >= 0) {
      hh_log("language: system setting %d (%s)", sn, sl);
      if (strcmp(sl, g_cfg.console_lang)) {
        snprintf(g_cfg.console_lang, sizeof(g_cfg.console_lang), "%s", sl);
        save_settings();
      }
    } else {
      hh_log("language: the system setting can't be read, the console's browser last said %s", g_cfg.console_lang[0] ? g_cfg.console_lang : "nothing yet");
    }
  }
  {
    char rl[1600];
    plat_registry_look(rl, sizeof(rl));
    hh_log("account look (read only): %s", rl);
    hh_log("shell helper library: %s", g_shell_note);
  }
  char ip[64] = "";
  char url[96];
  snprintf(url, sizeof(url), "http://127.0.0.1:%d/", HH_PORT);
  int first_boot_start = first_start_since_boot();
  {
    static start_notes_t sn; /* lives as long as the program: the thread below may use it later */
    sn.delay = g_cfg.start_delay;
    snprintf(sn.msg, sizeof(sn.msg), "%s", g_cfg.start_msg_on ? nt(g_cfg.start_msg) : ""); /* the preset in the menu's language */
    sn.running[0] = 0;
    int have_ip = plat_get_ip(ip, sizeof(ip)) == 0;
    if (g_cfg.quiet_start) {
      hh_log("startup: no notification (switched off in Start-Up Options)");
    } else if (have_ip)
      snprintf(sn.running, sizeof(sn.running), nt("Home Screen Manager %s running\nMenu: http://%s:%d%s"), HH_VERSION, ip, HH_PORT,
               g_reapplied ? nt("\n(re-hid tiles the system restored)") : "");
    else
      snprintf(sn.running, sizeof(sn.running), nt("Home Screen Manager %s running on port %d"), HH_VERSION, HH_PORT);
    /* HSM's own notification is either on or off and comes at once; only the message of the user's own waits */
    if (sn.running[0]) plat_notify("%s", sn.running);
    if (sn.delay > 0 && sn.msg[0]) {
      hh_log("startup: your own message waits %d s (Start-Up Options)", sn.delay);
      pthread_t nt;
      if (hh_thread(&nt, start_notes_thread, &sn, HH_STACK_MID) == 0) pthread_detach(nt);
      else send_start_msg(&sn);
    } else
      send_start_msg(&sn);
  }

  if (g_cfg.auto_check && g_cfg.repo[0]) upd_start_check(1);

  int open_menu = (g_cfg.open_browser == 1 ||
                   (g_cfg.open_browser == 2 && (was_running || !first_boot_start)));
  hh_log("startup: menu mode %d, already running %d, first start since boot %d -> %s",
         g_cfg.open_browser, was_running, first_boot_start, open_menu ? "open menu" : "quiet");
  if (open_menu && plat_launch_browser(url))
    plat_notify(nt("Home Screen Manager: couldn't open the browser.\nUse http://%s:%d from a phone/PC."),
                ip[0] ? ip : "<PS5-IP>", HH_PORT);

  animbg_start(); /* the animated background after its delay (if it is switched on) */

  /* keep the home screen de-cluttered after games are played */
  {
    pthread_t wd;
    /* it also puts custom backgrounds back (custom_reapply, custom_try_bg, find_slots): about 63 KB of tables before
     * SQLite, too much for the console's default thread stack of 64 KB */
    if (create_big_thread(&wd, rehide_watchdog, NULL) == 0) pthread_detach(wd);
    pthread_t sm;
    if (pthread_create(&sm, NULL, stall_monitor, NULL) == 0) pthread_detach(sm);
  }

  time_t last_check = time(NULL);
  time_t last_reopen = 0;
  long check_every = 30;
#ifdef HH_HOST
  if (getenv("HH_SELFCHECK_EVERY")) check_every = atol(getenv("HH_SELFCHECK_EVERY"));
#endif
  int frozen = 0;
  while (g_running) {
    struct pollfd pfd = {srv, POLLIN, 0};
    {
      /* the loop turns every half second: a much longer gap means the whole program was frozen (the console's
         rest mode, or heavy load) */
      time_t before = g_loop_beat, now = time(NULL);
      if (before && now - before >= 20) {
        hh_log("the menu loop did not turn for %lld s and is running again (the console in rest mode, or a long job)", (long long)(now - before));
        frozen = 1;
      }
    }
    g_loop_beat = time(NULL);
    if (g_loop_beat - g_alive_at >= 30) alive_touch();
#ifdef HH_HOST
    if (g_test_drop == 1) { g_test_drop = 0; close(srv); }       /* a closed socket */
    if (g_test_drop == 2) { /* a socket that listens somewhere else: nothing wrong to see, but nobody can connect */
      g_test_drop = 0;
      int other = socket(AF_INET, SOCK_STREAM, 0);
      struct sockaddr_in oa;
      memset(&oa, 0, sizeof(oa));
      oa.sin_family = AF_INET;
      oa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
      oa.sin_port = 0;
      if (other >= 0 && bind(other, (struct sockaddr *)&oa, sizeof(oa)) == 0 && listen(other, 4) == 0) {
        dup2(other, srv);
        close(other);
      }
    }
#endif
    if (srv < 0 || frozen || g_loop_beat - last_check >= check_every) {
      last_check = g_loop_beat;
      if (srv < 0) {
        if (g_loop_beat - last_reopen >= 3) { last_reopen = g_loop_beat; reopen_server(&srv, "it was not open"); }
      } else if (!menu_answers()) {
        reopen_server(&srv, frozen ? "nobody could connect after the program was frozen" : "nobody could connect");
        last_reopen = g_loop_beat;
      }
      frozen = 0;
    }
    if (srv < 0) { usleep(200000); continue; }
    int r = poll(&pfd, 1, 500);
    if (r < 0 && errno != EINTR) {
      reopen_server(&srv, "poll failed");
      continue;
    }
    if (r <= 0) continue;
    if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) {
      reopen_server(&srv, "the socket reported an error");
      continue;
    }
    int c = accept(srv, NULL, NULL);
    if (c < 0) {
      if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK && errno != ECONNABORTED) {
        hh_log("menu server: accept failed (%s)", strerror(errno));
        usleep(100000);
        reopen_server(&srv, "accept failed");
      }
      continue;
    }
    handle_client(c);
    close(c);
  }
  if (srv >= 0) close(srv);
  unlink(g_alive_path); /* a clean stop */
  plat_notify("%s", nt("Home Screen Manager closed"));
  return 0;
}

/* Desktop stand-ins for the PS5 services, used by the host test build. */
#include "platform.h"
#include "log.h"

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "third_party/sqlite/sqlite3.h"

void plat_init(void) {}

void plat_notify(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  printf("[notify] ");
  vprintf(fmt, ap);
  printf("\n");
  va_end(ap);
  fflush(stdout);
}

int plat_launch_browser(const char *url) {
  printf("[browser] would open %s\n", url);
  fflush(stdout);
  return 0;
}

/* HH_TEST_NO_SHELL=1: as on a firmware without the shell's helper library */
int plat_shell_init(char *out, size_t n) {
  if (getenv("HH_TEST_NO_SHELL")) {
    snprintf(out, n, "not there (host test), folders close the old way");
    return -1;
  }
  snprintf(out, n, "host build, folders close through the home screen");
  return 0;
}

int plat_go_home(void) {
  if (getenv("HH_TEST_NO_SHELL")) return -1;
  printf("[home] would go to the home screen\n");
  fflush(stdout);
  return 0;
}

int plat_show_game(const char *title_id) {
  if (getenv("HH_TEST_NO_SHELL")) return -1;
  printf("[home] would show %s\n", title_id);
  fflush(stdout);
  return 0;
}

int plat_browser_open(void) { return 0; }

void plat_describe_mount(const char *path, char *out, size_t n) {
  (void)path;
  snprintf(out, n, "host build: no mount information");
}

int plat_remount(const char *path, int rw, char *note, size_t n) {
  /* tests: HH_REMOUNT_FAIL makes it fail */
  if (getenv("HH_REMOUNT_FAIL")) {
    snprintf(note, n, "host test: refused");
    return -1;
  }
  snprintf(note, n, "host build: %s %s", path, rw ? "writable" : "read-only");
  return 0;
}

void plat_remount_check(const char *path, char *out, size_t n) {
  (void)path;
  if (n) snprintf(out, n, "host build: not asked");
}

void plat_mount_flags(const char *path, char *out, size_t n) {
  (void)path;
  if (n) snprintf(out, n, "flags: host build, no mount information");
}

/* host build: looks in /proc (open files and mappings) so that the probe can be tested */
int plat_files_in_use(const char *prefix, char *out, size_t n) {
  if (n == 0) return -1;
  out[0] = '\0';
  DIR *d = opendir("/proc");
  if (!d) {
    snprintf(out, n, "no /proc");
    return -1;
  }
  struct dirent *e;
  int lines = 0, procs = 0;
  size_t plen = strlen(prefix);
  while ((e = readdir(d))) {
    if (e->d_name[0] < '0' || e->d_name[0] > '9') continue;
    procs++;
    char comm[64] = "", p[300];
    snprintf(p, sizeof(p), "/proc/%s/comm", e->d_name);
    FILE *f = fopen(p, "r");
    if (f) {
      if (fgets(comm, sizeof(comm), f)) comm[strcspn(comm, "\n")] = 0;
      fclose(f);
    }
    char dp[300];
    snprintf(dp, sizeof(dp), "/proc/%s/fd", e->d_name);
    DIR *fd = opendir(dp);
    struct dirent *fe;
    while (fd && (fe = readdir(fd))) {
      char lp[600], tgt[600];
      snprintf(lp, sizeof(lp), "%s/%s", dp, fe->d_name);
      ssize_t k = readlink(lp, tgt, sizeof(tgt) - 1);
      if (k <= 0) continue;
      tgt[k] = 0;
      if (strncmp(tgt, prefix, plen) != 0) continue;
      size_t used = strlen(out);
      if (used + 400 < n) {
        snprintf(out + used, n - used, "%.20s %.60s: %.300s (open)\n", e->d_name, comm, tgt);
        lines++;
      }
    }
    if (fd) closedir(fd);
  }
  closedir(d);
  size_t used = strlen(out);
  if (used + 100 < n) snprintf(out + used, n - used, "(%d processes looked at, 0 of them did not let their open files be read)\n", procs);
  return lines;
}

/* tests: HH_USER_NAMES="0x1A2B3C4D=Billy;0x5E6F7A8B=Guest" */
int plat_user_name(unsigned user_id, char *buf, size_t n) {
  const char *e = getenv("HH_USER_NAMES");
  char key[16];
  if (n) buf[0] = '\0';
  if (!e || !n) return -1;
  snprintf(key, sizeof(key), "0x%08X=", user_id);
  const char *q = strstr(e, key);
  if (!q) return -1;
  q += strlen(key);
  size_t i = 0;
  while (q[i] && q[i] != ';' && i + 1 < n) { buf[i] = q[i]; i++; }
  buf[i] = '\0';
  return i ? 0 : -1;
}

/* tests: HH_FOREGROUND_NAME="Billy" */
int plat_foreground_user_name(char *buf, size_t n) {
  const char *e = getenv("HH_FOREGROUND_NAME");
  if (n) buf[0] = '\0';
  if (!e || !e[0] || !n) return -1;
  snprintf(buf, n, "%s", e);
  return 0;
}

/* tests: HH_FOREGROUND_ID=461557740 */
int plat_foreground_user_id(int *id) {
  const char *e = getenv("HH_FOREGROUND_ID");
  *id = -1;
  if (!e || !e[0]) return -1;
  *id = atoi(e);
  return 0;
}

void plat_preload_libs(void) {}

int plat_registry_look(char *out, size_t n) {
  snprintf(out, n, "not on this computer");
  return -1;
}

/* tests: the account values live in the file HH_TEST_ACCOUNTS, one line per slot: slot<TAB>name<TAB>16 hex<TAB>type<TAB>flags.
 * HH_TEST_ACCOUNTS_REFUSE=1 makes every write fail, like a console that refuses it. */
int plat_account_get(const char *uname, int *slot, unsigned char id[8], char *type, size_t tn, int *flags) {
  const char *p = getenv("HH_TEST_ACCOUNTS");
  FILE *f = p ? fopen(p, "r") : NULL;
  if (!f || !uname || !uname[0]) { if (f) fclose(f); return -1; }
  char line[256];
  int rc = -1;
  while (rc && fgets(line, sizeof(line), f)) {
    char name[64] = "", hex[40] = "", t[32] = "";
    int s = 0, fl = 0;
    line[strcspn(line, "\r\n")] = '\0';
    char *fld[5] = {0};
    int k = 0;
    for (char *q = line; k < 5 && q; k++) { fld[k] = q; q = strchr(q, '\t'); if (q) *q++ = '\0'; }
    if (k < 5 || !fld[4]) continue;
    s = atoi(fld[0]); snprintf(name, sizeof(name), "%s", fld[1]); snprintf(hex, sizeof(hex), "%s", fld[2]);
    snprintf(t, sizeof(t), "%s", fld[3]); fl = atoi(fld[4]);
    if (strcmp(name, uname) || strlen(hex) != 16) continue;
    for (int i = 0; i < 8; i++) { unsigned v; sscanf(hex + 2 * i, "%2x", &v); id[i] = (unsigned char)v; }
    snprintf(type, tn, "%s", t);
    *flags = fl, *slot = s, rc = 0;
  }
  fclose(f);
  return rc;
}

int plat_account_set(int slot, const unsigned char id[8], const char *type, int flags) {
  const char *p = getenv("HH_TEST_ACCOUNTS"), *r = getenv("HH_TEST_ACCOUNTS_REFUSE");
  if (!p || (r && r[0] == '1')) return -1;
  FILE *f = fopen(p, "r");
  if (!f) return -1;
  char out[4096] = "", line[256];
  size_t l = 0;
  int found = 0;
  while (fgets(line, sizeof(line), f)) {
    char copy[256], *tab;
    snprintf(copy, sizeof(copy), "%s", line);
    tab = strchr(copy, '\t');
    if (tab && atoi(copy) == slot) {
      char *t2 = strchr(tab + 1, '\t');
      if (t2) *t2 = '\0';
      l += (size_t)snprintf(out + l, sizeof(out) - l, "%d\t%s\t%02x%02x%02x%02x%02x%02x%02x%02x\t%s\t%d\n", slot, tab + 1, id[0], id[1], id[2],
                            id[3], id[4], id[5], id[6], id[7], type, flags);
      found = 1;
    } else l += (size_t)snprintf(out + l, sizeof(out) - l, "%s", line);
    if (l >= sizeof(out)) { fclose(f); return -1; }
  }
  fclose(f);
  if (!found) return -1;
  f = fopen(p, "w");
  if (!f) return -1;
  fputs(out, f);
  fclose(f);
  return 0;
}

/* tests: single registry values live in the file HH_TEST_REGISTRY, one line each: entity<TAB>value (strings and numbers alike).
 * HH_TEST_ACCOUNTS_REFUSE=1 makes every write fail here too. */
static int reg_find(int entity, char *out, size_t n) {
  const char *p = getenv("HH_TEST_REGISTRY");
  FILE *f = p ? fopen(p, "r") : NULL;
  if (n) out[0] = '\0';
  if (!f) return -1;
  char line[300];
  int rc = -1;
  while (rc && fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n")] = '\0';
    char *t = strchr(line, '\t');
    if (t && atoi(line) == entity) snprintf(out, n, "%s", t + 1), rc = 0;
  }
  fclose(f);
  return rc;
}
static int reg_put(int entity, const char *val) {
  const char *p = getenv("HH_TEST_REGISTRY"), *r = getenv("HH_TEST_ACCOUNTS_REFUSE");
  if (!p || (r && r[0] == '1')) return -1;
  /* HH_TEST_REG_REFUSE: comma-separated entities the console won't let us write (the value is left as it is) */
  const char *ref = getenv("HH_TEST_REG_REFUSE");
  if (ref && ref[0]) {
    char want[16];
    snprintf(want, sizeof(want), "%d", entity);
    for (const char *q = ref; (q = strstr(q, want)); q += strlen(want)) {
      char before = q == ref ? ',' : q[-1], after = q[strlen(want)];
      if ((before == ',' || before == '\0') && (after == ',' || after == '\0')) return -1;
    }
  }
  char out[16384] = "", line[300];
  size_t l = 0;
  FILE *f = fopen(p, "r");
  if (f) {
    while (fgets(line, sizeof(line), f) && l < sizeof(out))
      if (atoi(line) != entity) l += (size_t)snprintf(out + l, sizeof(out) - l, "%s", line);
    fclose(f);
  }
  if (l + 100 >= sizeof(out)) return -1;
  snprintf(out + l, sizeof(out) - l, "%d\t%s\n", entity, val);
  if (!(f = fopen(p, "w"))) return -1;
  fputs(out, f);
  fclose(f);
  return 0;
}
int plat_reg_get_str(int entity, char *buf, size_t n) { return reg_find(entity, buf, n); }
int plat_reg_set_str(int entity, const char *val, size_t size) {
  char v[300];
  snprintf(v, sizeof(v), "%.*s", (int)(size && size < sizeof(v) ? size : sizeof(v) - 1), val);
  return reg_put(entity, v);
}
int plat_reg_get_int(int entity, int *val) {
  char v[64];
  *val = 0;
  if (reg_find(entity, v, sizeof(v))) return -1;
  *val = atoi(v);
  return 0;
}
int plat_reg_set_int(int entity, int val) {
  char v[32];
  snprintf(v, sizeof(v), "%d", val);
  return reg_put(entity, v);
}

int plat_system_lang(int *out) {
  const char *e = getenv("HH_SYSTEM_LANG");
  if (!e || !e[0]) return -1;
  *out = atoi(e);
  return 0;
}

int plat_get_ip(char *buf, size_t n) {
  snprintf(buf, n, "127.0.0.1");
  return 0;
}

/* Pretend launcher. One game runs at a time, like on the console:
 *   HH_FAKE_RUNNING=PPSA02000      a game already running at start
 *   HH_FAKE_LAUNCH=TID=0x80940031  force an error code for a title */
static char g_game[16] = "";
static uint32_t g_game_id = 0;
static uint32_t g_next_id = 0x60000100;
static int g_game_init = 0;

static void game_init(void) {
  if (g_game_init) return;
  g_game_init = 1;
  const char *r = getenv("HH_FAKE_RUNNING");
  if (r && strlen(r) == 9) {
    snprintf(g_game, sizeof(g_game), "%s", r);
    g_game_id = g_next_id++;
  }
}

static int fake_code(const char *tid) {
  const char *m = getenv("HH_FAKE_LAUNCH");
  if (!m) return 0;
  const char *p = strstr(m, tid);
  if (!p || p[9] != '=') return 0;
  return (int)strtoul(p + 10, NULL, 16);
}

static long g_game_gone_at; /* tests: when the "closing" game is gone (ms), 0 = not closing */
static long now_ms(void) {
  struct timespec ts;
  clock_gettime(CLOCK_REALTIME, &ts);
  return (long)ts.tv_sec * 1000L + ts.tv_nsec / 1000000;
}

int plat_launch_app(const char *title_id, uint32_t *app_id) {
  game_init();
  *app_id = 0;
  int forced = fake_code(title_id);
  if (forced) {
    printf("[launch] %s -> 0x%08X (forced)\n", title_id, (unsigned)forced);
    fflush(stdout);
    return forced;
  }
  int game = strncmp(title_id, "NPXS", 4) != 0;
  if (game && g_game[0] && !strcmp(g_game, title_id)) {
    printf("[launch] %s is already running\n", title_id);
    fflush(stdout);
    return (int)LNC_ERR_ALREADY_RUNNING;
  }
  if (game && g_game[0]) {
    printf("[launch] %s refused: %s is running\n", title_id, g_game);
    fflush(stdout);
    /* tests: HH_TEST_GAME_CLOSING=1: the running game is just closing, gone half a second later */
    if (getenv("HH_TEST_GAME_CLOSING")) g_game_gone_at = now_ms() + 500;
    return (int)LNC_ERR_KILL_NEEDED;
  }
  *app_id = g_next_id++;
  if (game) {
    snprintf(g_game, sizeof(g_game), "%s", title_id);
    g_game_id = *app_id;
  }
  printf("[launch] would start %s (app %08x)\n", title_id, *app_id);
  fflush(stdout);
  return 0;
}

int plat_app_id(const char *title_id, uint32_t *app_id) {
  game_init();
  if (g_game[0] && !strcmp(g_game, title_id)) {
    *app_id = g_game_id;
    return 0;
  }
  if (!strcmp(title_id, "NPXS40169")) { /* the browser showing the menu */
    *app_id = 0x60000001;
    return 0;
  }
  return -1;
}

int plat_running_game(char *title_id, size_t n, uint32_t *app_id) {
  if (g_game_gone_at) {
    if (now_ms() >= g_game_gone_at) {
      g_game[0] = '\0';
      g_game_gone_at = 0;
    }
  }
  /* tests: HH_RUNNING_FILE names a file holding the running game's title id
   * (empty or missing = none), so a game can "close" without a launch */
  const char *rf = getenv("HH_RUNNING_FILE");
  if (rf) {
    char b[32] = "";
    FILE *fp = fopen(rf, "r");
    if (fp) {
      if (fgets(b, sizeof(b), fp)) b[strcspn(b, "\r\n ")] = '\0';
      fclose(fp);
    }
    if (!b[0]) return -1;
    snprintf(title_id, n, "%s", b);
    *app_id = 0x1000;
    return 0;
  }
  game_init();
  if (!g_game[0]) return -1;
  snprintf(title_id, n, "%s", g_game);
  *app_id = g_game_id;
  return 0;
}

int plat_running_mini(char *title_id, size_t n, uint32_t *app_id) {
  /* tests: HH_MINI_FILE names a file holding the title id of an open small app (empty or missing = none) */
  const char *mf = getenv("HH_MINI_FILE");
  char b[32] = "";
  FILE *fp = mf ? fopen(mf, "r") : NULL;
  if (fp) {
    if (fgets(b, sizeof(b), fp)) b[strcspn(b, "\r\n ")] = '\0';
    fclose(fp);
  }
  if (!b[0]) return -1;
  snprintf(title_id, n, "%s", b);
  *app_id = 0x2000;
  return 0;
}

int plat_kill_app(uint32_t app_id, char *report, size_t n) {
  game_init();
  snprintf(report, n, "kill %08x -> ok", app_id);
  printf("[lnc] would close app %08x\n", app_id);
  fflush(stdout);
  if (app_id == g_game_id) {
    g_game[0] = '\0';
    g_game_id = 0;
  }
  return 0;
}

int plat_boot_id(char *out, size_t n) {
  const char *e = getenv("HH_BOOT_ID");
  if (e) {
    snprintf(out, n, "%s", e);
    return 0;
  }
  FILE *f = fopen("/proc/sys/kernel/random/boot_id", "r");
  if (!f) return -1;
  if (!fgets(out, (int)n, f)) out[0] = '\0';
  fclose(f);
  out[strcspn(out, "\r\n")] = '\0';
  return out[0] ? 0 : -1;
}

int plat_onionhen(void) { return getenv("HH_ONIONHEN") != NULL; }

int plat_fw_version(char *out, size_t n) {
  const char *e = getenv("HH_FW_VERSION");
  snprintf(out, n, "%s", e && e[0] ? e : "13.60");
  return 0;
}

int plat_shellui_pid(void) {
  /* tests: HH_SHELLUI_FILE holds the pid the "home screen" has right now (0 = none) */
  const char *f = getenv("HH_SHELLUI_FILE");
  if (!f) return 1000;
  FILE *fp = fopen(f, "r");
  if (!fp) return -1;
  int v = -1;
  if (fscanf(fp, "%d", &v) != 1) v = -1;
  fclose(fp);
  return v;
}

int plat_reload_shellui(void) {
  printf("[shellui] would restart SceShellUI\n");
  fflush(stdout);
  return 0;
}

/* Plain-HTTP client for tests (the console build uses the system HTTPS stack). */
static int http_once(const char *url, int *status, char *location, size_t locsz,
                     unsigned char **out, size_t *out_len, size_t max,
                     volatile long long *progress) {
  if (strncmp(url, "http://", 7) != 0) return -2;
  char host[256], path[1024] = "/";
  const char *h = url + 7, *slash = strchr(h, '/');
  size_t hl = slash ? (size_t)(slash - h) : strlen(h);
  if (hl >= sizeof(host)) return -1;
  memcpy(host, h, hl);
  host[hl] = '\0';
  if (slash) snprintf(path, sizeof(path), "%s", slash);
  char port[8] = "80";
  char *colon = strchr(host, ':');
  if (colon) {
    *colon = '\0';
    snprintf(port, sizeof(port), "%s", colon + 1);
  }
  struct addrinfo hints = {0}, *ai = NULL;
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  if (getaddrinfo(host, port, &hints, &ai) || !ai) return -1;
  int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd < 0 || connect(fd, ai->ai_addr, ai->ai_addrlen)) {
    freeaddrinfo(ai);
    if (fd >= 0) close(fd);
    return -1;
  }
  freeaddrinfo(ai);
  char reqbuf[1400];
  int rl = snprintf(reqbuf, sizeof(reqbuf),
                    "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: HomeScreenManager-host\r\n\r\n", path, host);
  send(fd, reqbuf, (size_t)rl, 0);
  size_t cap = 65536, len = 0;
  unsigned char *b = malloc(cap);
  for (;;) {
    if (len == cap) {
      cap *= 2;
      b = realloc(b, cap);
    }
    ssize_t n = recv(fd, b + len, cap - len, 0);
    if (n <= 0) break;
    len += (size_t)n;
  }
  close(fd);
  unsigned char *body = NULL;
  for (size_t i = 0; i + 3 < len; i++)
    if (!memcmp(b + i, "\r\n\r\n", 4)) { body = b + i + 4; break; }
  if (!body) { free(b); return -1; }
  *status = atoi((char *)b + 9);
  location[0] = '\0';
  for (unsigned char *p = b; p < body; p++)
    if ((p == b || p[-1] == '\n') && !strncasecmp((char *)p, "location:", 9)) {
      char *v = (char *)p + 9;
      while (*v == ' ') v++;
      size_t n = strcspn(v, "\r\n");
      if (n < locsz) { memcpy(location, v, n); location[n] = '\0'; }
    }
  size_t blen = len - (size_t)(body - b);
  if (blen > max) { free(b); return -3; }
  *out = malloc(blen ? blen : 1);
  memcpy(*out, body, blen);
  *out_len = blen;
  if (progress) *progress = (long long)blen;
  free(b);
  return 0;
}

const char *plat_http_last_step(void) { return ""; }

int plat_http_get(const char *url, unsigned char **out, size_t *out_len,
                  size_t max, volatile long long *progress) {
  char cur[1024], loc[1024];
  snprintf(cur, sizeof(cur), "%s", url);
  *out = NULL;
  *out_len = 0;
  for (int hop = 0; hop < 6; hop++) {
    int status = 0;
    unsigned char *b = NULL;
    size_t bl = 0;
    int rc = http_once(cur, &status, loc, sizeof(loc), &b, &bl, max, progress);
    if (rc) return rc;
    if (status >= 300 && status < 400 && loc[0]) {
      free(b);
      snprintf(cur, sizeof(cur), "%s", loc);
      continue;
    }
    if (status != 200) {
      free(b);
      return status;
    }
    *out = b;
    *out_len = bl;
    return 200;
  }
  return -4;
}

/* Plays SceShellCore: registering a tile adds rows to app.db (on the Media
 * tab, like a real launcher tile); removing it deletes them. */
static sqlite3 *open_app_db(void) {
  const char *p = getenv("HH_APP_DB");
  sqlite3 *db = NULL;
  if (!p || sqlite3_open_v2(p, &db, SQLITE_OPEN_READWRITE, NULL) != SQLITE_OK) {
    if (db) sqlite3_close(db);
    return NULL;
  }
  sqlite3_busy_timeout(db, 5000);
  return db;
}

static int host_register(const char *title_id, const char *app_dir);
static int g_nocover;
void plat_install_set_nocover(int on) { g_nocover = on; }

/* tests: every tile in the list is registered by one call, as on the console */
int plat_app_install_many(const char (*ids)[16], int n, const char *app_dir) {
  const char *dl = getenv("HH_INSTALL_DELAY_MS");
  int delay_ms = dl ? atoi(dl) : 0;
  hh_log("install %s: host test build (%d tile(s))%s", ids[0], n, delay_ms > 0 ? " (slow install simulated)" : "");
  if (delay_ms > 0) usleep((useconds_t)delay_ms * 1000);
  int rc = 0;
  for (int i = 0; i < n; i++) {
    int r = host_register(ids[i], app_dir);
    if (i == 0) rc = r;
  }
  if (getenv("HH_ONE_ONLY")) return rc;
  return rc;
}

int plat_app_install(const char *title_id, const char *app_dir) {
  /* tests: HH_INSTALL_DELAY_MS makes the install slow, like the console's on newer firmware */
  const char *dl = getenv("HH_INSTALL_DELAY_MS");
  int delay_ms = dl ? atoi(dl) : 0;
  hh_log("install %s: host test build%s", title_id, delay_ms > 0 ? " (slow install simulated)" : "");
  /* tests: HH_INSTALL_SQL is run on app.db half way through a slow install (the console showing hidden tiles again) */
  const char *isql = getenv("HH_INSTALL_SQL");
  if (isql && delay_ms > 0) {
    usleep((useconds_t)delay_ms * 500);
    sqlite3 *db = open_app_db();
    if (db) {
      sqlite3_exec(db, isql, NULL, NULL, NULL);
      sqlite3_close(db);
    }
    usleep((useconds_t)delay_ms * 500);
  } else if (delay_ms > 0) {
    usleep((useconds_t)delay_ms * 1000);
  }
  /* tests: HH_INSTALL_MKDIR=<dir>:<dir>... are made during the install (the console writing game folders into the cover) */
  const char *mk = getenv("HH_INSTALL_MKDIR");
  if (mk) {
    char list[2048];
    snprintf(list, sizeof(list), "%s", mk);
    for (char *sp = NULL, *t = strtok_r(list, ":", &sp); t; t = strtok_r(NULL, ":", &sp)) mkdir(t, 0777);
  }
  int rc = host_register(title_id, app_dir);
  /* tests: HH_INSTALL_ALL=1 behaves like the console without the fast function: every tile folder
   * that is waiting gets registered by this one call */
  if (getenv("HH_INSTALL_ALL")) {
    DIR *d = opendir(app_dir);
    struct dirent *e;
    while (d && (e = readdir(d))) {
      if (strncmp(e->d_name, "HHFD", 4) == 0 && strcmp(e->d_name, title_id) != 0) host_register(e->d_name, app_dir);
    }
    if (d) closedir(d);
  }
  return rc;
}

static int host_register(const char *title_id, const char *app_dir) {
  char path[600], name[200] = "";
  snprintf(path, sizeof(path), "%s/%s/sce_sys/param.json", app_dir, title_id);
  FILE *f = fopen(path, "r");
  if (!f) return -1;
  char json[4096];
  size_t n = fread(json, 1, sizeof(json) - 1, f);
  fclose(f);
  json[n] = '\0';
  /* tests: HH_TEST_INSTALL_NEEDS=<tile>:<cover> (tile normal|cat0|mg, cover cover|nocover) or never: a console that
   * only registers a folder tile that way */
  const char *need = getenv("HH_TEST_INSTALL_NEEDS");
  if (need && !strncmp(title_id, "HHFD", 4)) {
    const char *tile = strstr(json, "\"applicationCategoryType\": 0,") ? "cat0" : strstr(json, "\"attribute\": 0,") ? "mg" : "normal";
    char want[48];
    snprintf(want, sizeof(want), "%s:%s", tile, g_nocover ? "nocover" : "cover");
    int ok = !strcmp(need, want);
    hh_log("install %s: host console takes it: %s", title_id, ok ? "yes" : "no");
    if (!ok) return 0; /* accepted, but never shows up in app.db */
  }
  json[n] = '\0';
  char *t = strstr(json, "\"titleName\":");
  if (t) {
    t += 12;
    while (*t == ' ' || *t == '"') t++;
    size_t i = 0;
    while (*t && *t != '"' && i < sizeof(name) - 1) name[i++] = *t++;
    name[i] = '\0';
  }
  snprintf(path, sizeof(path), "%s/%s/sce_sys/icon0.png", app_dir, title_id);
  struct stat st;
  if (stat(path, &st) || st.st_size < 100) return -2;
  sqlite3 *db = open_app_db();
  if (!db) return -3;
  sqlite3_stmt *q;
  char sql[300];
  if (sqlite3_prepare_v2(db, "SELECT name FROM sqlite_master WHERE type='table' AND name LIKE 'tbl_iconinfo_%'",
                         -1, &q, NULL) == SQLITE_OK) {
    while (sqlite3_step(q) == SQLITE_ROW) {
      sqlite3_stmt *ins;
      const char *tbl = (const char *)sqlite3_column_text(q, 0);
      /* like the console: the tile's picture path is registered where the table has a place for it */
      int has_icon = 0;
      char chk[300];
      snprintf(chk, sizeof(chk), "SELECT count(*) FROM pragma_table_info('%s') WHERE name='icon0Info'", tbl);
      sqlite3_stmt *c2;
      if (sqlite3_prepare_v2(db, chk, -1, &c2, NULL) == SQLITE_OK) {
        if (sqlite3_step(c2) == SQLITE_ROW) has_icon = sqlite3_column_int(c2, 0) > 0;
        sqlite3_finalize(c2);
      }
      snprintf(sql, sizeof(sql),
               has_icon ? "INSERT OR REPLACE INTO \"%s\"(titleId, titleName, dispLocation, visible, installStatus, icon0Info) "
                          "VALUES(?1, ?2, COALESCE((SELECT dispLocation FROM \"%s\" WHERE titleId=?1), 188), 1, 2, ?3)"
                        : "INSERT OR REPLACE INTO \"%s\"(titleId, titleName, dispLocation, visible, installStatus) "
                          "VALUES(?1, ?2, COALESCE((SELECT dispLocation FROM \"%s\" WHERE titleId=?1), 188), 1, 2)",
               tbl, tbl);
      if (sqlite3_prepare_v2(db, sql, -1, &ins, NULL) == SQLITE_OK) {
        char icon[600];
        const char *am = getenv("HH_APPMETA_DIR");
        snprintf(icon, sizeof(icon), "%s/%s/icon0.png", am ? am : "/user/appmeta", title_id);
        sqlite3_bind_text(ins, 1, title_id, -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(ins, 2, name, -1, SQLITE_TRANSIENT);
        if (has_icon) sqlite3_bind_text(ins, 3, icon, -1, SQLITE_TRANSIENT);
        sqlite3_step(ins);
        sqlite3_finalize(ins);

        /* and, like the console, a concept row that holds the name and the picture path */
        if (!strncmp(tbl, "tbl_iconinfo_", 13)) {
          char ctbl[160], cid[64], q2[500];
          snprintf(ctbl, sizeof(ctbl), "tbl_concepticoninfo_%s", tbl + 13);
          snprintf(cid, sizeof(cid), "cid:local:%s", title_id);
          snprintf(q2, sizeof(q2),
                   "SELECT (SELECT count(*) FROM sqlite_master WHERE type='table' AND name='%s') "
                   "AND (SELECT count(*) FROM pragma_table_info('%s') WHERE name='localConceptId')", ctbl, tbl);
          sqlite3_stmt *c3;
          int concept_ok = 0;
          if (sqlite3_prepare_v2(db, q2, -1, &c3, NULL) == SQLITE_OK) {
            if (sqlite3_step(c3) == SQLITE_ROW) concept_ok = sqlite3_column_int(c3, 0) > 0;
            sqlite3_finalize(c3);
          }
          if (concept_ok) {
            sqlite3_stmt *u3;
            snprintf(q2, sizeof(q2), "UPDATE \"%s\" SET localConceptId=?1 WHERE titleId=?2", tbl);
            if (sqlite3_prepare_v2(db, q2, -1, &u3, NULL) == SQLITE_OK) {
              sqlite3_bind_text(u3, 1, cid, -1, SQLITE_TRANSIENT);
              sqlite3_bind_text(u3, 2, title_id, -1, SQLITE_TRANSIENT);
              sqlite3_step(u3);
              sqlite3_finalize(u3);
            }
            snprintf(q2, sizeof(q2), "DELETE FROM \"%s\" WHERE localConceptId=?1", ctbl);
            if (sqlite3_prepare_v2(db, q2, -1, &u3, NULL) == SQLITE_OK) {
              sqlite3_bind_text(u3, 1, cid, -1, SQLITE_TRANSIENT);
              sqlite3_step(u3);
              sqlite3_finalize(u3);
            }
            snprintf(q2, sizeof(q2), "INSERT INTO \"%s\"(localConceptId, conceptName, icon0Info) VALUES(?1, ?2, ?3)", ctbl);
            if (sqlite3_prepare_v2(db, q2, -1, &u3, NULL) == SQLITE_OK) {
              sqlite3_bind_text(u3, 1, cid, -1, SQLITE_TRANSIENT);
              sqlite3_bind_text(u3, 2, name, -1, SQLITE_TRANSIENT);
              sqlite3_bind_text(u3, 3, icon, -1, SQLITE_TRANSIENT);
              sqlite3_step(u3);
              sqlite3_finalize(u3);
            }
          }
        }
      }
    }
    sqlite3_finalize(q);
  }
  sqlite3_close(db);
  printf("[appinst] installed %s (%s)\n", title_id, name);
  fflush(stdout);
  return 0;
}

int plat_app_uninstall(const char *title_id) {
  /* tests: HH_UNINSTALL_KEEPS_ROWS=1 is a console that says the uninstall worked but leaves the tile in app.db */
  if (getenv("HH_UNINSTALL_KEEPS_ROWS")) return 0;
  sqlite3 *db = open_app_db();
  if (!db) return -3;
  sqlite3_stmt *q;
  char sql[300];
  if (sqlite3_prepare_v2(db, "SELECT name FROM sqlite_master WHERE type='table' AND name LIKE 'tbl_iconinfo_%'",
                         -1, &q, NULL) == SQLITE_OK) {
    while (sqlite3_step(q) == SQLITE_ROW) {
      sqlite3_stmt *del;
      const char *tbl = (const char *)sqlite3_column_text(q, 0);
      /* the concept row the fake installer added goes too (it is only there for tables that have one) */
      if (!strncmp(tbl, "tbl_iconinfo_", 13)) {
        char cs[320];
        snprintf(cs, sizeof(cs), "DELETE FROM \"tbl_concepticoninfo_%s\" WHERE localConceptId=?1", tbl + 13);
        char cid[64];
        snprintf(cid, sizeof(cid), "cid:local:%s", title_id);
        if (sqlite3_prepare_v2(db, cs, -1, &del, NULL) == SQLITE_OK) {
          sqlite3_bind_text(del, 1, cid, -1, SQLITE_TRANSIENT);
          sqlite3_step(del);
          sqlite3_finalize(del);
        }
      }
      snprintf(sql, sizeof(sql), "DELETE FROM \"%s\" WHERE titleId=?1", tbl);
      if (sqlite3_prepare_v2(db, sql, -1, &del, NULL) == SQLITE_OK) {
        sqlite3_bind_text(del, 1, title_id, -1, SQLITE_TRANSIENT);
        sqlite3_step(del);
        sqlite3_finalize(del);
      }
    }
    sqlite3_finalize(q);
  }
  sqlite3_close(db);
  printf("[appinst] removed %s\n", title_id);
  fflush(stdout);
  return 0;
}

void plat_set_process_name(const char *name) { (void)name; }
void plat_set_stage_dir(const char *dir) { (void)dir; }
void plat_unmask_leftover(void) {}
void plat_stage_cleanup(void) {}
/* host: a folder on another device than its parent is a mount point */
int plat_is_mount(const char *path) {
  char parent[1024];
  snprintf(parent, sizeof(parent), "%s/..", path);
  struct stat a, b;
  if (stat(path, &a) || stat(parent, &b)) return 0;
  return a.st_dev != b.st_dev;
}
void plat_app_dir_state(char *out, size_t n) { snprintf(out, n, "host build: no cover"); }

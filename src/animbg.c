#include "bigthread.h"
#include "animbg.h"

#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#include "icons.h"
#include "json.h"
#include "log.h"
#include "notify_text.h"
#include "platform.h"
#include "usbpics.h"
#include "font.h"

/* ---- the built-in program ---------------------------------------------------------------------------------------
 * The PS5 build carries third_party/animated_backgrounds' build (the Makefile passes its path as HH_ANIM_ELF).
 * The desktop test build carries a short stand-in, so the tests can see what reaches the ELF loader. */
#ifndef HH_HOST
__asm__(".section .rodata\n"
        ".global hh_anim_elf\n"
        ".global hh_anim_elf_end\n"
        ".balign 16\n"
        "hh_anim_elf:\n"
        ".incbin \"" HH_ANIM_ELF "\"\n"
        "hh_anim_elf_end:\n"
        ".previous\n");
extern const unsigned char hh_anim_elf[];
extern const unsigned char hh_anim_elf_end[];
#define ANIM_ELF hh_anim_elf
#define ANIM_ELF_LEN ((size_t)(hh_anim_elf_end - hh_anim_elf))
#else
static const unsigned char kTestElf[] = "HSM-TEST-ANIMATED-BACKGROUNDS-ELF";
#define ANIM_ELF kTestElf
#define ANIM_ELF_LEN (sizeof(kTestElf) - 1)
#endif

#define MAX_VIDEOS 20
#define MAX_VIDEO_BYTES USBVIDEO_MAX_BYTES                 /* 300 MB */
#define MIN_FREE_BYTES (2ull * 1024 * 1024 * 1024)          /* an upload must leave 2 GB free */
#define MAX_USERS 16
#define NAME_MAX_LEN 100
#define MAX_PICS 20                                         /* own wallpapers for Zoom / Ken Burns */
#define PIC_NAME_LEN 40                                     /* "wall_<seconds>_<n>.png" */

static char g_dir[300];       /* <data dir>/animated_backgrounds (LiveShell's own folder in HSM's build) */
static char g_vdir[320];      /* its video folder */
static char g_cfg_path[340];  /* Home Screen Manager's settings for it */
static char g_pdir[320];      /* the uploaded wallpapers: <appmeta>/hsm_animbg, where the home screen can load pictures */
static char g_tdir[320];      /* their small copies for the menu: <animated_backgrounds>/pic_thumbs */
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static time_t g_hsm_start;
/* Safety net: a note is left before each start and removed once the video has played for a minute. Still there at
   the next start = the console froze, crashed or was restarted soon after the last start: no start by itself then. */
static int g_skipped;         /* this run skipped its start for that reason (the menu shows it until Apply / Turn off) */
static time_t g_play_since;   /* the video plays since (0 = not playing) */

static void start_note_path(char *p, size_t n) { snprintf(p, n, "%s/start_check", g_dir); }

static int ok_seconds(void) {
#ifdef HH_HOST
  if (getenv("HH_TEST_ANIM_OK_S")) return atoi(getenv("HH_TEST_ANIM_OK_S")); /* tests */
#endif
  return 60;
}

/* ---- settings ----------------------------------------------------------------------------------------------------- */
typedef struct {
  char id[16];             /* the user id as the console's tables have it (0461557740) */
  int on;                  /* the animated background shows for this user */
  char video[NAME_MAX_LEN + 1]; /* this user's video (a file name in the video folder), "" = the first one */
  char pic[PIC_NAME_LEN + 1];   /* this user's own wallpaper for Zoom / Ken Burns, "" = the first one */
  /* the random wallpaper: every one is shown once per round, never the same twice in a row */
  char picseen[MAX_PICS * (PIC_NAME_LEN + 1) + 2]; /* " name name ... " shown in this round */
  char piclast[PIC_NAME_LEN + 1];                  /* the one shown last */
} anim_user_t;

typedef struct {
  int on;
  int delay_ms;            /* after Home Screen Manager starts */
  int random;              /* a random video at every start and home screen restart */
  int autonext;            /* 0 off, 1 in order, 2 shuffle */
  int menuhide;            /* the normal background in Settings and system apps */
  int gamehide;            /* no video while a game is open in the background */
  int noauto;              /* not started when Home Screen Manager starts (only Apply starts it) */
  int volume;              /* 0..100 */
  int dim;                 /* 0..80 % */
  int vignette;            /* 0..100 % */
  int bgtype;              /* 0 video, 1 zoom on the highlighted tile's background, 2 Ken Burns effect (zoom and move; no video) */
  int zoomstr;             /* the zoom: 5..30 % bigger */
  int zoomdur;             /* one zoom in (or out): 1500..20000 ms (Zoom speed / Movement speed) */
  int rndfx;               /* Random effect on every start: HSM's start and Apply pick one */
  char fxbag[4];           /* the effects still to come in this round ("201": Ken Burns, video, zoom) */
  int fxlast;              /* the effect picked last (-1: none yet) */
  int fxevery;             /* with rndfx: minutes after which the next game start, game close or folder opening brings
                            * another effect (0: only HSM start and Apply) */
  int picmode;             /* Zoom / Ken Burns: 0 on the tiles' own wallpapers, 1 on an uploaded wallpaper for all */
  int picrandom;           /* a random uploaded wallpaper at every HSM start and Apply */
  int picevery;            /* with picrandom: minutes after which the next game start, game close or folder opening brings
                            * another one (0: only HSM start and Apply) */
  int nusers;
  anim_user_t users[MAX_USERS];
} anim_cfg_t;

static anim_cfg_t g_cfg;

static void defaults(anim_cfg_t *c) {
  memset(c, 0, sizeof(*c));
  c->delay_ms = 60000; /* 1 minute */
  c->menuhide = 1;     /* LiveShell's default (the safer one) */
  c->dim = 25;         /* LiveShell's default */
  c->zoomstr = 10;
  c->zoomdur = 5000; /* speed 5 in the menu */
  c->fxlast = -1;
}

/* the delay choices: none, 1 s to 10 s in whole seconds, then 15 s to 5 minutes */
static int delay_ok(int ms) {
  static const int more[] = {15000, 20000, 25000, 30000, 40000, 50000, 60000, 90000, 120000, 180000, 240000, 300000};
  if (ms >= 0 && ms <= 10000 && ms % 1000 == 0) return 1;
  for (unsigned i = 0; i < sizeof(more) / sizeof(more[0]); i++)
    if (ms == more[i]) return 1;
  return 0;
}

/* the wallpaper timer's steps, the same as the other timers (minutes, 0 = only HSM start and Apply) */
static int pic_every_ok(int m) {
  static const int ok[] = {0, 5, 10, 15, 30, 60, 90, 120};
  for (size_t i = 0; i < sizeof(ok) / sizeof(ok[0]); i++)
    if (m == ok[i]) return m;
  return 0;
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

/* a video's file name: letters, digits, space . _ - ( ), ending in .mp4, no folder */
static int name_ok(const char *n) {
  size_t l = strlen(n);
  if (l < 5 || l > NAME_MAX_LEN || n[0] == '.' || strcasecmp(n + l - 4, ".mp4")) return 0;
  for (const char *p = n; *p; p++) {
    unsigned char c = (unsigned char)*p;
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || strchr(" ._-()", c))) return 0;
  }
  return 1;
}

/* the same name with anything else made a "_" (an upload or a USB file with other characters) */
static void clean_name(const char *in, char *out, size_t n) {
  const char *sl = strrchr(in, '/');
  if (sl) in = sl + 1;
  size_t k = 0;
  for (const unsigned char *p = (const unsigned char *)in; *p && k + 1 < n && k < NAME_MAX_LEN; p++) {
    unsigned char c = *p;
    if (c >= 0x80) {
      while ((p[1] & 0xC0) == 0x80) p++; /* one "_" per character, not per byte */
      out[k++] = '_';
    } else out[k++] = (char)(((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || strchr(" ._-()", c)) ? c : '_');
  }
  out[k] = '\0';
  while (k && out[0] == '.') memmove(out, out + 1, k--); /* no hidden files */
  size_t l = strlen(out);
  if (l < 4 || strcasecmp(out + l - 4, ".mp4")) {
    if (l > NAME_MAX_LEN - 4) l = NAME_MAX_LEN - 4;
    snprintf(out + l, n - l, ".mp4");
  }
}

static void load_cfg(void) {
  defaults(&g_cfg);
  FILE *f = fopen(g_cfg_path, "r");
  if (!f) return;
  char line[1024]; /* picseen= holds up to 20 wallpaper names */
  while (fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n")] = '\0';
    int v;
    if (sscanf(line, "on=%d", &v) == 1) g_cfg.on = v ? 1 : 0;
    else if (sscanf(line, "delay_ms=%d", &v) == 1 && delay_ok(v)) g_cfg.delay_ms = v;
    else if (sscanf(line, "random=%d", &v) == 1) g_cfg.random = v ? 1 : 0;
    else if (sscanf(line, "autonext=%d", &v) == 1) g_cfg.autonext = clampi(v, 0, 2);
    else if (sscanf(line, "menuhide=%d", &v) == 1) g_cfg.menuhide = v ? 1 : 0;
    else if (sscanf(line, "gamehide=%d", &v) == 1) g_cfg.gamehide = v ? 1 : 0;
    else if (sscanf(line, "noauto=%d", &v) == 1) g_cfg.noauto = v ? 1 : 0;
    else if (sscanf(line, "rndfx=%d", &v) == 1) g_cfg.rndfx = v ? 1 : 0;
    else if (sscanf(line, "fxlast=%d", &v) == 1) g_cfg.fxlast = clampi(v, -1, 2);
    else if (!strncmp(line, "fxbag=", 6)) {
      int k = 0;
      for (const char *q = line + 6; *q && k < 3; q++)
        if (*q >= '0' && *q <= '2' && !memchr(g_cfg.fxbag, *q, (size_t)k)) g_cfg.fxbag[k++] = *q;
      g_cfg.fxbag[k] = 0;
    }
    else if (sscanf(line, "volume=%d", &v) == 1) g_cfg.volume = clampi(v, 0, 100);
    else if (sscanf(line, "dim=%d", &v) == 1) g_cfg.dim = clampi(v, 0, 80);
    else if (sscanf(line, "vignette=%d", &v) == 1) g_cfg.vignette = clampi(v, 0, 100) / 5 * 5;
    else if (sscanf(line, "bgtype=%d", &v) == 1) g_cfg.bgtype = clampi(v, 0, 2);
    else if (sscanf(line, "picmode=%d", &v) == 1) g_cfg.picmode = v ? 1 : 0;
    else if (sscanf(line, "picrandom=%d", &v) == 1) g_cfg.picrandom = v ? 1 : 0;
    else if (sscanf(line, "picevery=%d", &v) == 1) g_cfg.picevery = pic_every_ok(v);
    else if (sscanf(line, "fxevery=%d", &v) == 1) g_cfg.fxevery = pic_every_ok(v);
    else if (!strncmp(line, "picseen=", 8) || !strncmp(line, "piclast=", 8)) { /* <id>:<names> (after the user= lines) */
      char id[16] = "";
      const char *colon = strchr(line + 8, ':');
      if (colon && colon - (line + 8) < 16) {
        snprintf(id, sizeof(id), "%.*s", (int)(colon - (line + 8)), line + 8);
        for (int i = 0; i < g_cfg.nusers; i++)
          if (!strcmp(g_cfg.users[i].id, id)) {
            if (line[3] == 's') snprintf(g_cfg.users[i].picseen, sizeof(g_cfg.users[i].picseen), " %s ", colon + 1);
            else snprintf(g_cfg.users[i].piclast, sizeof(g_cfg.users[i].piclast), "%s", colon + 1);
          }
      }
    }
    else if (!strncmp(line, "userpic=", 8)) { /* userpic=<id>:<picture> (after the user= lines) */
      char id[16] = "", nm[PIC_NAME_LEN + 1] = "";
      if (sscanf(line + 8, "%15[0-9]:%40s", id, nm) == 2)
        for (int i = 0; i < g_cfg.nusers; i++)
          if (!strcmp(g_cfg.users[i].id, id)) snprintf(g_cfg.users[i].pic, sizeof(g_cfg.users[i].pic), "%s", nm);
    }
    else if (sscanf(line, "zoomstr=%d", &v) == 1) g_cfg.zoomstr = clampi(v, 5, 30);
    else if (sscanf(line, "zoomdur=%d", &v) == 1) g_cfg.zoomdur = clampi(v <= 60 ? v * 1000 : v, 1500, 20000); /* was seconds */
    else if (!strncmp(line, "user=", 5) && g_cfg.nusers < MAX_USERS) {
      /* user=<id>:<on>:<video> */
      anim_user_t *u = &g_cfg.users[g_cfg.nusers];
      char id[16] = "";
      int on = 1, used = 0;
      if (sscanf(line + 5, "%15[0-9]:%d:%n", id, &on, &used) >= 2 && used > 0) {
        snprintf(u->id, sizeof(u->id), "%s", id);
        u->on = on ? 1 : 0;
        snprintf(u->video, sizeof(u->video), "%s", name_ok(line + 5 + used) ? line + 5 + used : "");
        g_cfg.nusers++;
      }
    }
  }
  fclose(f);
}

static int save_cfg(void) {
  char tmp[360];
  snprintf(tmp, sizeof(tmp), "%s.tmp", g_cfg_path);
  FILE *f = fopen(tmp, "w");
  if (!f) return -1;
  fprintf(f, "on=%d\ndelay_ms=%d\nrandom=%d\nautonext=%d\nmenuhide=%d\ngamehide=%d\nvolume=%d\ndim=%d\nvignette=%d\nbgtype=%d\nzoomstr=%d\nzoomdur=%d\nnoauto=%d\nrndfx=%d\nfxbag=%s\nfxlast=%d\n",
          g_cfg.on, g_cfg.delay_ms, g_cfg.random, g_cfg.autonext, g_cfg.menuhide, g_cfg.gamehide, g_cfg.volume, g_cfg.dim, g_cfg.vignette,
          g_cfg.bgtype, g_cfg.zoomstr, g_cfg.zoomdur, g_cfg.noauto, g_cfg.rndfx, g_cfg.fxbag, g_cfg.fxlast);
  for (int i = 0; i < g_cfg.nusers; i++) fprintf(f, "user=%s:%d:%s\n", g_cfg.users[i].id, g_cfg.users[i].on, g_cfg.users[i].video);
  fprintf(f, "picmode=%d\npicrandom=%d\npicevery=%d\nfxevery=%d\n", g_cfg.picmode, g_cfg.picrandom, g_cfg.picevery, g_cfg.fxevery);
  for (int i = 0; i < g_cfg.nusers; i++) {
    const anim_user_t *u = &g_cfg.users[i];
    if (u->pic[0]) fprintf(f, "userpic=%s:%s\n", u->id, u->pic);
    char seen[sizeof(u->picseen)];
    size_t a = strspn(u->picseen, " ");
    snprintf(seen, sizeof(seen), "%s", u->picseen + a);
    for (size_t l = strlen(seen); l && seen[l - 1] == ' '; l--) seen[l - 1] = '\0';
    if (seen[0]) fprintf(f, "picseen=%s:%s\n", u->id, seen);
    if (u->piclast[0]) fprintf(f, "piclast=%s:%s\n", u->id, u->piclast);
  }
  int bad = ferror(f);
  if (fclose(f) || bad) {
    unlink(tmp);
    return -1;
  }
  return rename(tmp, g_cfg_path);
}

/* ---- videos ------------------------------------------------------------------------------------------------------- */
typedef struct {
  char name[NAME_MAX_LEN + 1];
  long long size;
} video_t;

static int list_videos(video_t *out, int max) {
  int n = 0;
  DIR *d = opendir(g_vdir);
  if (!d) return 0;
  struct dirent *e;
  while ((e = readdir(d)) && n < max) {
    if (!name_ok(e->d_name)) continue; /* at most NAME_MAX_LEN characters */
    size_t nl = strlen(e->d_name);
    char p[sizeof(g_vdir) + NAME_MAX_LEN + 2];
    struct stat st;
    memcpy(p, g_vdir, strlen(g_vdir));
    p[strlen(g_vdir)] = '/';
    memcpy(p + strlen(g_vdir) + 1, e->d_name, nl + 1);
    if (stat(p, &st) || !S_ISREG(st.st_mode)) continue;
    memcpy(out[n].name, e->d_name, nl + 1);
    out[n].size = (long long)st.st_size;
    n++;
  }
  closedir(d);
  for (int i = 1; i < n; i++) /* by name */
    for (int j = i; j > 0 && strcasecmp(out[j - 1].name, out[j].name) > 0; j--) {
      video_t t = out[j];
      out[j] = out[j - 1];
      out[j - 1] = t;
    }
  return n;
}

static int video_exists(const char *name) {
  char p[512];
  struct stat st;
  snprintf(p, sizeof(p), "%s/%s", g_vdir, name);
  return name_ok(name) && !stat(p, &st) && S_ISREG(st.st_mode);
}

static long long free_bytes(void) {
#ifdef HH_HOST
  const char *e = getenv("HH_TEST_FREE_MB"); /* tests */
  if (e && e[0]) return atoll(e) * 1024 * 1024;
#endif
  struct statvfs sv;
  if (statvfs(g_vdir, &sv)) return -1;
  return (long long)sv.f_bavail * (long long)sv.f_frsize;
}

/* ---- the video check: LiveShell's own (clip_info / clip_problem), with Home Screen Manager's 1080p limit -----------
 * Only the video's header is read. The console's home screen plays: H.264 up to level 4.2, HEVC up to level 4.1,
 * 8-bit 4:2:0, at most 1920x1088, not fragmented, not cut off. */
typedef struct {
  int read;          /* a video track was found */
  char codec[8];     /* "avc", "hevc" or another sample entry type */
  unsigned w, h;
  int level;         /* H.264: 42 = 4.2; HEVC: level_idc (123 = 4.1) */
  int bits;          /* bit depth */
  int chroma;        /* 1 = 4:2:0, 2 = 4:2:2, 3 = 4:4:4 */
  int cut;           /* the file ends before its last box does */
  int frag;          /* fragmented MP4 (samples in moof boxes): the console's player refuses it */
  int mp4;           /* the file starts like an MP4 (its first box has a name of 4 letters) */
} clipinfo_t;

static const unsigned char *g_m; /* the moov box being read, and its length (clip_info only) */
static size_t g_mn;
static int mu8(size_t at) { return at < g_mn ? g_m[at] : 0; }
static unsigned mbe16(size_t at) { return ((unsigned)mu8(at) << 8) | (unsigned)mu8(at + 1); }
static unsigned mbe32(size_t at) { return (mbe16(at) << 16) | mbe16(at + 2); }
/* where 4 bytes first occur from "from" on, or (size_t)-1 (std::string::find) */
static size_t mfind(const char *four, size_t from) {
  for (size_t i = from; i + 4 <= g_mn; i++)
    if (!memcmp(g_m + i, four, 4)) return i;
  return (size_t)-1;
}

static void clip_info(const char *path, clipinfo_t *ci) {
  memset(ci, 0, sizeof(*ci));
  ci->bits = 8;
  ci->chroma = 1;
  struct stat st;
  if (stat(path, &st)) return;
  int fd = open(path, O_RDONLY);
  if (fd < 0) return;
  long long off = 0, fsize = (long long)st.st_size;
  unsigned char h[16];
  while (off + 8 <= fsize && pread(fd, h, 8, off) == 8) {
    if (!off) {
      ci->mp4 = 1;
      for (int i = 4; i < 8; i++)
        if (!((h[i] >= 'a' && h[i] <= 'z') || (h[i] >= 'A' && h[i] <= 'Z') || (h[i] >= '0' && h[i] <= '9') || h[i] == ' ')) ci->mp4 = 0;
    }
    long long size = ((long long)h[0] << 24) | (h[1] << 16) | (h[2] << 8) | h[3];
    long long head = 8;
    if (size == 1) {
      if (pread(fd, h + 8, 8, off + 8) != 8) break;
      size = 0;
      for (int i = 8; i < 16; ++i) size = (size << 8) | h[i];
      head = 16;
    } else if (size == 0) {
      size = fsize - off;
    }
    if (size < head) break;
    if (off + size > fsize) {
      ci->cut = 1; /* a box runs past the end: the copy or download was cut off */
      break;
    }
    if (!memcmp(h + 4, "moov", 4)) {
      size_t n = (size_t)(size < 8 * 1024 * 1024 ? size : 8 * 1024 * 1024);
      unsigned char *moov = malloc(n);
      if (moov && pread(fd, moov, n, off) == (ssize_t)n) {
        g_m = moov;
        g_mn = n;
        ci->frag = mfind("mvex", 0) != (size_t)-1; /* "movie extends": the samples come in moof boxes */
        /* The picture the decoder gets: the video sample entry's width/height (16 bits each, 24 bytes after its type).
         * Not tkhd: that is the display size (a little over 1920 for a 1920x1080 clip with non-square pixels). */
        static const char *const types[] = {"avc1", "avc3", "hvc1", "hev1", "vp09", "av01", "mp4v", "mjpg"};
        for (unsigned t = 0; t < sizeof(types) / sizeof(types[0]); t++) {
          const char *type = types[t];
          size_t at = mfind(type, 0);
          if (at == (size_t)-1 || at < 4 || at + 32 > n) continue;
          ci->read = 1;
          ci->w = mbe32(at + 28) >> 16;
          ci->h = mbe32(at + 28) & 0xFFFF;
          /* LiveShell checks only type[1] and type[2] here, which takes "hvc1" for H.264 too (its level, bit depth and
           * colour format are then never read). Home Screen Manager looks at the whole name. */
          int avc = type[0] == 'a' && type[1] == 'v' && type[2] == 'c';
          int hevc = type[0] == 'h';
          snprintf(ci->codec, sizeof(ci->codec), "%s", avc ? "avc" : hevc ? "hevc" : type);
          /* its decoder settings box follows within the sample entry */
          size_t cfg = mfind(avc ? "avcC" : "hvcC", at);
          if ((avc || hevc) && cfg != (size_t)-1 && cfg < at + 512) {
            size_t p = cfg + 4; /* the box's payload */
            if (avc) {
              int profile = mu8(p + 1);
              ci->level = mu8(p + 3);
              if ((mu8(p + 5) & 0x1F) > 0 && mbe16(p + 6) >= 4) ci->level = mu8(p + 6 + 2 + 3); /* the SPS's own level */
              ci->bits = profile == 110 || profile == 122 || profile == 244 ? 10 : 8;
              ci->chroma = profile == 122 ? 2 : profile == 244 ? 3 : 1;
              if (profile == 100 || profile == 110 || profile == 122 || profile == 244) {
                /* High profiles: chroma format + bit depth after the SPS / PPS lists */
                size_t q = p + 6;
                for (int k = mu8(p + 5) & 0x1F; k > 0 && q + 2 <= n; --k) q += 2 + mbe16(q);
                if (q < n)
                  for (int k = mu8(q++); k > 0 && q + 2 <= n; --k) q += 2 + mbe16(q);
                if (q + 3 <= n && (mu8(q) & 0xFC) == 0xFC) { /* reserved bits set = the fields are there */
                  ci->chroma = mu8(q) & 3;
                  ci->bits = 8 + (mu8(q + 1) & 7);
                }
              }
            } else {
              ci->level = mu8(p + 12);
              ci->chroma = mu8(p + 16) & 3;
              ci->bits = 8 + (mu8(p + 17) & 7);
              if ((mu8(p + 1) & 0x1F) == 2 && ci->bits < 10) ci->bits = 10; /* Main 10 */
            }
          }
          break;
        }
        if (!ci->read) /* no video sample entry found: the track header */
          for (size_t at = mfind("tkhd", 0); at != (size_t)-1 && at >= 4; at = mfind("tkhd", at + 4)) {
            size_t box = at - 4, wat = box + (mu8(at + 4) == 1 ? 96 : 84);
            if (wat + 8 <= n) {
              if ((mbe32(wat) >> 16) > ci->w) ci->w = mbe32(wat) >> 16;
              if ((mbe32(wat + 4) >> 16) > ci->h) ci->h = mbe32(wat + 4) >> 16;
            }
          }
        g_m = NULL;
        g_mn = 0;
      }
      free(moov);
    }
    off += size; /* on to the end: a cut-off file shows in its last box */
  }
  close(fd);
}

static pthread_mutex_t g_check_lock = PTHREAD_MUTEX_INITIALIZER; /* clip_info uses g_m / g_mn */

int animbg_check_video(const char *path, char *err, size_t errsz) {
  clipinfo_t ci;
  pthread_mutex_lock(&g_check_lock);
  clip_info(path, &ci);
  pthread_mutex_unlock(&g_check_lock);
  if (!ci.mp4) snprintf(err, errsz, "This file is not an MP4 video.");
  else if (ci.cut) snprintf(err, errsz, "The video file is cut off. Copy it again.");
  else if (ci.frag) snprintf(err, errsz, "This video is a fragmented MP4, which the console can't play. Convert it first.");
  else if (ci.w > 1920 || ci.h > 1088)
    snprintf(err, errsz, "This video is bigger than 1080p (%ux%u). Use a video of up to 1920x1080.", ci.w, ci.h);
  else if (!ci.read) snprintf(err, errsz, "No video track was found in this file.");
  else if (strcmp(ci.codec, "avc") && strcmp(ci.codec, "hevc"))
    snprintf(err, errsz, "This is a %s video. It needs to be H.264 or HEVC.",
             !strcmp(ci.codec, "vp09") ? "VP9" : !strcmp(ci.codec, "av01") ? "AV1" : !strcmp(ci.codec, "mp4v") ? "MPEG-4" : ci.codec);
  else if (ci.bits > 8) snprintf(err, errsz, "This video has %d-bit colour. It needs 8-bit.", ci.bits);
  else if (ci.chroma == 2 || ci.chroma == 3) snprintf(err, errsz, "This video has %s colour. It needs 4:2:0.", ci.chroma == 2 ? "4:2:2" : "4:4:4");
  else if (!strcmp(ci.codec, "avc") && ci.level > 42)
    snprintf(err, errsz, "This video is H.264 level %d.%d. The highest is 4.2.", ci.level / 10, ci.level % 10);
  else if (!strcmp(ci.codec, "hevc") && ci.level > 123)
    snprintf(err, errsz, "This video is HEVC level %d.%d. The highest is 4.1.", ci.level / 30, ci.level % 30 / 3);
  else return 0;
  return -1;
}

/* ---- talking to the running copy (127.0.0.1:9050) and the ELF loader (9021) ---------------------------------------- */
static int api_port(void) {
#ifdef HH_HOST
  const char *e = getenv("HH_TEST_ANIM_PORT");
  if (e && e[0]) return atoi(e);
#endif
  return 9050;
}

static int loader_port(void) {
#ifdef HH_HOST
  const char *e = getenv("HH_TEST_LOADER_PORT");
  if (e && e[0]) return atoi(e);
#endif
  return 9021;
}

static long long mono_ms(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

/* The connection attempt itself has a time limit too (a plain connect() can wait far longer than the socket
   timeouts when the other side's connection part is stuck). */
static int connect_local(int port, int timeout_s) {
  int s = socket(AF_INET, SOCK_STREAM, 0);
  if (s < 0) return -1;
  struct timeval tv = {timeout_s, 0};
  setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
  setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
  struct sockaddr_in a;
  memset(&a, 0, sizeof(a));
  a.sin_family = AF_INET;
  a.sin_port = htons((unsigned short)port);
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  int fl = fcntl(s, F_GETFL, 0);
  if (fl < 0 || fcntl(s, F_SETFL, fl | O_NONBLOCK) < 0) {
    close(s);
    return -1;
  }
  if (connect(s, (struct sockaddr *)&a, sizeof(a))) {
    if (errno != EINPROGRESS) {
      close(s);
      return -1;
    }
    struct pollfd pf = {s, POLLOUT, 0};
    int err = 0;
    socklen_t el = sizeof(err);
    if (poll(&pf, 1, timeout_s * 1000) != 1 || getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &el) || err) {
      close(s);
      return -1;
    }
  }
  fcntl(s, F_SETFL, fl);
  return s;
}

/* GET path on the running copy. The HTTP status, or -1 if nothing answers. *body is malloc'd (NUL-terminated). */
static int live_get(const char *path, char **body, size_t *len) {
  *body = NULL;
  *len = 0;
  /* a few seconds at most for the whole answer: a stuck copy must never hold up the menu */
  const int limit_s = 5;
  long long until = mono_ms() + limit_s * 1000;
  int s = connect_local(api_port(), limit_s);
  if (s < 0) return -1;
  char req[1200];
  int rl = snprintf(req, sizeof(req), "GET %s HTTP/1.0\r\nHost: 127.0.0.1\r\n\r\n", path);
  if (rl <= 0 || (size_t)rl >= sizeof(req) || send(s, req, (size_t)rl, 0) != rl) {
    close(s);
    return -1;
  }
  size_t cap = 64 * 1024, n = 0;
  char *b = malloc(cap + 1);
  if (!b) {
    close(s);
    return -1;
  }
  for (;;) {
    if (n == cap) {
      if (cap >= 16u * 1024 * 1024) break;
      char *nb = realloc(b, cap * 2 + 1);
      if (!nb) break;
      b = nb;
      cap *= 2;
    }
    long long left = until - mono_ms();
    struct pollfd pf = {s, POLLIN, 0};
    if (left <= 0 || poll(&pf, 1, (int)left) != 1) break; /* too slow: taken as no answer */
    ssize_t r = recv(s, b + n, cap - n, 0);
    if (r < 0 && errno == EINTR) continue;
    if (r <= 0) break;
    n += (size_t)r;
  }
  close(s);
  b[n] = '\0';
  char *sep = strstr(b, "\r\n\r\n");
  int status = (n > 12 && !strncmp(b, "HTTP/1.", 7)) ? atoi(b + 9) : -1;
  if (!sep || status < 100) {
    free(b);
    return -1;
  }
  size_t off = (size_t)(sep + 4 - b);
  memmove(b, b + off, n - off + 1);
  *body = b;
  *len = n - off;
  return status;
}

static int live_call(const char *path) {
  char *b;
  size_t n;
  int st = live_get(path, &b, &n);
  free(b);
  return st;
}

/* 0 nothing answers, 1 Home Screen Manager's copy, 2 another LiveShell (the real one, loaded on its own) */
static int g_rejoin; /* ours waits to go back into the home screen after a font change (from its last answer) */

static int who_runs_playing(int *playing) {
  char *b;
  size_t n;
  int st = live_get("/api/state", &b, &n);
  int r = st < 0 ? 0 : (st == 200 && b && strstr(b, "\"hsm\":true")) ? 1 : 2;
  g_rejoin = r == 1 && strstr(b, "\"rejoin\":true") != NULL;
  if (playing) *playing = r == 1 && strstr(b, "\"status\":\"playing ") != NULL; /* ours shows a video now */
  free(b);
  return r;
}

static int who_runs(void) { return who_runs_playing(NULL); }

/* the running copy's index of a video (its list: newest first), -1 if it has none */
static int live_index(const char *name) {
  char *b;
  size_t n;
  if (live_get("/api/state", &b, &n) != 200) {
    free(b);
    return -1;
  }
  char want[512];
  snprintf(want, sizeof(want), "%s/%s", g_vdir, name);
  int max = 4000, found = -1;
  json_tok_t *t = malloc(sizeof(json_tok_t) * (size_t)max);
  int nt = t ? json_parse(b, n, t, max) : -1;
  int vids = nt > 0 ? json_get(b, t, nt, 0, "videos") : -1;
  for (int i = 0; vids >= 0 && found < 0; i++) {
    int v = json_at(t, nt, vids, i);
    if (v < 0) break;
    char p[512];
    if (json_str(b, t, json_get(b, t, nt, v, "path"), p, sizeof(p)) == 0 && !strcmp(p, want)) found = i;
  }
  free(t);
  free(b);
  return found;
}

static int live_launch(void) {
  int s = connect_local(loader_port(), 10);
  if (s < 0) {
    hh_log("animated backgrounds: the ELF loader doesn't answer on port %d, not started", loader_port());
    return -1;
  }
  const unsigned char *p = ANIM_ELF;
  size_t off = 0, len = ANIM_ELF_LEN;
  while (off < len) {
    ssize_t n = send(s, p + off, len - off, 0);
    if (n < 0 && errno == EINTR) continue;
    if (n <= 0) break;
    off += (size_t)n;
  }
  close(s);
  hh_log("animated backgrounds: started (%zu of %zu bytes handed to the ELF loader)", off, len);
  return off == len ? 0 : -1;
}

/* ---- passing the settings on -------------------------------------------------------------------------------------- */
static long user_num(const char *id) { return strtol(id, NULL, 10); } /* LiveShell writes the id without the leading 0 */

/* the video a user gets with Random off: their own pick, or the first video */
static const char *user_video(const anim_user_t *u, const video_t *v, int nv) {
  if (u && u->video[0] && video_exists(u->video)) return u->video;
  return nv ? v[0].name : "";
}

/* ---- uploaded wallpapers for Zoom / Ken Burns ----------------------------------------------------------------------
 * Each one is saved full size (1920x1080 PNG) in <appmeta>/hsm_animbg, where the home screen loads the games' own
 * pictures from, so it is never blown up; a small copy for the menu goes in <animated_backgrounds>/pic_thumbs. */
typedef struct {
  char name[PIC_NAME_LEN + 1];
} pic_t;

/* "wall_<digits>_<digits>.png": made by us, no spaces (the home screen part reads the path as one word) */
static int pic_name_ok(const char *n) {
  const char *p = n;
  if (strncmp(p, "wall_", 5)) return 0;
  p += 5;
  if (*p < '0' || *p > '9') return 0;
  while (*p >= '0' && *p <= '9') p++;
  if (*p++ != '_' || *p < '0' || *p > '9') return 0;
  while (*p >= '0' && *p <= '9') p++;
  return !strcmp(p, ".png") && strlen(n) <= PIC_NAME_LEN;
}

static int list_pics(pic_t *out, int max) {
  int n = 0;
  DIR *d = g_pdir[0] ? opendir(g_pdir) : NULL;
  if (!d) return 0;
  struct dirent *e;
  while ((e = readdir(d)) && n < max)
    if (pic_name_ok(e->d_name)) { /* at most PIC_NAME_LEN characters (checked) */
      memcpy(out[n].name, e->d_name, strlen(e->d_name) + 1);
      n++;
    }
  closedir(d);
  for (int i = 1; i < n; i++) /* oldest first (the seconds in the name), then by the number */
    for (int j = i; j > 0; j--) {
      long a = atol(out[j - 1].name + 5), b = atol(out[j].name + 5);
      const char *ua = strchr(out[j - 1].name + 5, '_'), *ub = strchr(out[j].name + 5, '_');
      if (a < b || (a == b && atol(ua + 1) <= atol(ub + 1))) break;
      pic_t t = out[j];
      out[j] = out[j - 1];
      out[j - 1] = t;
    }
  return n;
}

static int pic_exists(const char *name) {
  char p[512];
  struct stat st;
  snprintf(p, sizeof(p), "%s/%s", g_pdir, name);
  return pic_name_ok(name) && !stat(p, &st) && S_ISREG(st.st_mode);
}

/* the wallpaper a user gets: a random one (Random on), their own pick, or the first one */
/* the random wallpaper: one not shown yet in this round (each one once, then a new round), never the one shown last */
static const char *pic_round_pick(anim_user_t *u, const pic_t *p, int np) {
  int cand[MAX_PICS], nc = 0;
  for (int pass = 0; pass < 2 && !nc; pass++) {
    if (pass) u->picseen[0] = '\0'; /* all shown: a new round */
    for (int i = 0; i < np; i++) {
      char pat[64];
      snprintf(pat, sizeof(pat), " %.40s ", p[i].name);
      if (strstr(u->picseen, pat)) continue;
      if (np > 1 && !strcmp(p[i].name, u->piclast)) continue; /* not the same twice in a row */
      cand[nc++] = i;
    }
  }
  if (!nc) cand[nc++] = 0; /* only one wallpaper */
  const char *n = p[cand[rand() % nc]].name;
  size_t l = strlen(u->picseen);
  if (!l) snprintf(u->picseen, sizeof(u->picseen), " "), l = 1;
  if (l + strlen(n) + 2 < sizeof(u->picseen)) snprintf(u->picseen + l, sizeof(u->picseen) - l, "%s ", n);
  snprintf(u->piclast, sizeof(u->piclast), "%s", n);
  return n;
}

/* the wallpaper a user gets: a random one (Random on), their own pick, or the first one */
static const char *user_pic(anim_user_t *u, const pic_t *p, int np, int random) {
  if (!np) return "";
  if (random) return pic_round_pick(u, p, np);
  if (u && u->pic[0] && pic_exists(u->pic)) return u->pic;
  return p[0].name;
}

static int write_text(const char *path, const char *text) {
  char tmp[400];
  snprintf(tmp, sizeof(tmp), "%s.tmp", path);
  FILE *f = fopen(tmp, "w");
  if (!f) return -1;
  fputs(text, f);
  int bad = ferror(f);
  if (fclose(f) || bad) {
    unlink(tmp);
    return -1;
  }
  return rename(tmp, path);
}

/* userwall.txt: each user's own video ("<id>=<path>"), which LiveShell plays when that user signs in (Random off) */
static void write_userwall(const video_t *v, int nv) {
  strbuf_t sb;
  sb_init(&sb);
  for (int i = 0; i < g_cfg.nusers; i++) {
    const char *nm = user_video(&g_cfg.users[i], v, nv);
    if (nm[0]) sb_printf(&sb, "%ld=%s/%s\n", user_num(g_cfg.users[i].id), g_vdir, nm);
  }
  char p[360];
  snprintf(p, sizeof(p), "%s/userwall.txt", g_dir);
  write_text(p, sb.data ? sb.data : "");
  sb_free(&sb);
}

/* userpic.txt: each user's uploaded wallpaper for Zoom / Ken Burns ("<id>=<path>"), read by the copy whenever it
 * passes the zoom on. Empty while the tiles' own wallpapers are used. A random pick is made here, so a new one comes at
 * every HSM start and Apply. */
static time_t g_pic_last; /* when a random wallpaper was last picked (for the timer) */
static void write_userpic(void) {
  strbuf_t sb;
  sb_init(&sb);
  pic_t p[MAX_PICS];
  int np = g_cfg.bgtype && g_cfg.picmode ? list_pics(p, MAX_PICS) : 0;
  for (int i = 0; i < g_cfg.nusers && np; i++)
    sb_printf(&sb, "%ld=%s/%s\n", user_num(g_cfg.users[i].id), g_pdir, user_pic(&g_cfg.users[i], p, np, g_cfg.picrandom));
  if (np && g_cfg.picrandom) {
    g_pic_last = time(NULL);
    save_cfg(); /* where each user is in the round of random wallpapers */
  }
  char path[360];
  snprintf(path, sizeof(path), "%s/userpic.txt", g_dir);
  write_text(path, sb.data ? sb.data : "");
  sb_free(&sb);
}

static void offusers(char *out, size_t n) {
  size_t k = (size_t)snprintf(out, n, ",");
  for (int i = 0; i < g_cfg.nusers && k < n; i++)
    if (!g_cfg.users[i].on) k += (size_t)snprintf(out + k, n - k, "%ld,", user_num(g_cfg.users[i].id));
}

/* Before a start: LiveShell's own settings file (config.txt), in its format, and the users' videos. */
static void write_config(void) {
  video_t v[MAX_VIDEOS];
  int nv = list_videos(v, MAX_VIDEOS);
  int fg = -1;
  plat_foreground_user_id(&fg);
  const anim_user_t *first = NULL;
  for (int i = 0; i < g_cfg.nusers; i++)
    if (user_num(g_cfg.users[i].id) == fg) first = &g_cfg.users[i];
  if (!first && g_cfg.nusers) first = &g_cfg.users[0];
  char off[MAX_USERS * 12 + 4];
  offusers(off, sizeof(off));
  char *text = malloc(4096);
  if (!text) return;
  snprintf(text, 4096,
           "enabled=1\nvideo=%s%s%s\ndim=%d\nvolume=%d\nlooks=0 0 %d 0\nshuffle=%d\nmenuhide=%d\ngamehide=%d\nautonext=%d\n"
           "offusers=%s\npergameonly=0\ngamevideos=1\nstoreonly=0\nparallax=0\ntint=0\nlaunchfx=1\nresume=0\n"
           "zoom=%d\nzoomstr=%d\nzoomdur=%d\nzoommove=%d\n",
           nv ? g_vdir : "", nv ? "/" : "", user_video(first, v, nv), g_cfg.dim, g_cfg.volume, g_cfg.vignette, g_cfg.random,
           g_cfg.menuhide, g_cfg.gamehide, g_cfg.autonext, off, g_cfg.bgtype ? 1 : 0, g_cfg.zoomstr, g_cfg.zoomdur,
           g_cfg.bgtype == 2 ? 100 : 0); /* Ken Burns: the copy pans over all the room the zoom gives */
  char p[360];
  snprintf(p, sizeof(p), "%s/config.txt", g_dir);
  write_text(p, text);
  free(text);
  write_userwall(v, nv);
  write_userpic();
}

/* The copy is running: the settings through its own controls (no home screen restart). old = the settings
   before this Apply: the video playing now is only swapped when the signed-in user's choice changed. */
static void push_settings(const anim_cfg_t *old) {
  char q[160];
  snprintf(q, sizeof(q), "/api/dim?v=%d", g_cfg.dim);
  live_call(q);
  snprintf(q, sizeof(q), "/api/volume?v=%d", g_cfg.volume);
  live_call(q);
  snprintf(q, sizeof(q), "/api/look?k=vignette&v=%d", g_cfg.vignette);
  live_call(q);
  snprintf(q, sizeof(q), "/api/autonext?m=%d", g_cfg.autonext);
  live_call(q);
  live_call("/api/launchfx?m=1"); /* game launch effect: always Cinematic (a slow push-in, then the fade) */
  snprintf(q, sizeof(q), "/api/set?k=shuffle&v=%d", g_cfg.random);
  live_call(q);
  snprintf(q, sizeof(q), "/api/set?k=menuhide&v=%d", g_cfg.menuhide);
  live_call(q);
  snprintf(q, sizeof(q), "/api/set?k=gamehide&v=%d", g_cfg.gamehide);
  live_call(q);
  for (int i = 0; i < g_cfg.nusers; i++) {
    snprintf(q, sizeof(q), "/api/user?id=%ld&on=%d", user_num(g_cfg.users[i].id), g_cfg.users[i].on);
    live_call(q);
  }
  write_userpic(); /* first: the zoom below passes the signed-in user's wallpaper on with it */
  snprintf(q, sizeof(q), "/api/zoom?s=%d&d=%d&m=%d", g_cfg.zoomstr, g_cfg.zoomdur, g_cfg.bgtype == 2 ? 100 : 0);
  live_call(q);
  video_t v[MAX_VIDEOS];
  int nv = list_videos(v, MAX_VIDEOS);
  write_userwall(v, nv); /* first: picking the signed-in user's video below writes that user's line again */
  if (!old->bgtype != !g_cfg.bgtype) { /* the zoom instead of the video, or back (the copy stops / starts the video) */
    snprintf(q, sizeof(q), "/api/set?k=zoom&v=%d", g_cfg.bgtype ? 1 : 0);
    live_call(q);
  }
  if (!g_cfg.random && !g_cfg.bgtype) {
    int fg = -1;
    plat_foreground_user_id(&fg);
    const anim_user_t *me = NULL;
    for (int i = 0; i < g_cfg.nusers; i++)
      if (user_num(g_cfg.users[i].id) == fg) me = &g_cfg.users[i];
    const anim_user_t *was = NULL;
    for (int i = 0; me && i < old->nusers; i++)
      if (user_num(old->users[i].id) == user_num(me->id)) was = &old->users[i];
    /* unchanged (auto-next or a random pick may play another video now): it plays on */
    int changed = me && (old->random || old->bgtype || !was || was->on != me->on || strcmp(was->video, me->video));
    const char *nm = changed ? user_video(me, v, nv) : "";
    int idx = nm[0] ? live_index(nm) : -1;
    if (idx >= 0) {
      snprintf(q, sizeof(q), "/api/select?i=%d", idx);
      live_call(q);
    }
  }
}

/* ---- markers: a crash stop or a failed start (the copy writes them; it shows no notifications of its own) ---------- */
static void check_markers(void) {
  char p[360];
  snprintf(p, sizeof(p), "%s/stopped_crash", g_dir);
  if (!access(p, F_OK)) {
    unlink(p);
    hh_log("animated backgrounds: stopped because the home screen crashed twice soon after it joined (details in animated_backgrounds/liveshell.log)");
    plat_notify("%s", nt("Home Screen Manager: Animated Backgrounds stopped because the home screen crashed."));
  }
  snprintf(p, sizeof(p), "%s/start_failed", g_dir);
  if (!access(p, F_OK)) {
    unlink(p);
    hh_log("animated backgrounds: could not join the home screen (details in animated_backgrounds/liveshell.log)");
    plat_notify("%s", nt("Home Screen Manager: Animated Backgrounds could not start."));
  }
}

/* Home Screen Manager restarts the home screen itself: a note for the copy, so it doesn't take that as a crash. */
void animbg_planned_restart(int before) {
  if (!g_dir[0]) return;
  char p[360];
  snprintf(p, sizeof(p), "%s/planned_restart", g_dir);
  if (before)
    write_text(p, before == 2 ? "font\n" : "1\n"); /* "font": LiveShell waits until the new home screen is steady */
  else
    unlink(p); /* the restart didn't happen */
}

static time_t g_fx_last; /* when a random effect was last picked (for the timer) */

/* Random effect on every start: all three (Ken Burns 2, video 0 only with videos, zoom 1) in a random order, then a
   new round; never the same one twice in a row, also from one round to the next. */
static void pick_effect(anim_cfg_t *c) {
  g_fx_last = time(NULL);
  video_t v[MAX_VIDEOS];
  int have_video = list_videos(v, MAX_VIDEOS) > 0;
  char ok[4] = "";
  int k = 0;
  for (const char *q = c->fxbag; *q && k < 3; q++) /* drop video if there is none now */
    if (*q != '0' || have_video) ok[k++] = *q;
  ok[k] = 0;
  if (!ok[0]) { /* a new round */
    char all[4] = "21";
    if (have_video) strcat(all, "0");
    int n = (int)strlen(all);
    for (int i = n - 1; i > 0; i--) { /* shuffle */
      int j = rand() % (i + 1);
      char t = all[i]; all[i] = all[j]; all[j] = t;
    }
    if (n > 1 && all[0] - '0' == c->fxlast) { /* not the same twice in a row */
      char t = all[0]; all[0] = all[1]; all[1] = t;
    }
    snprintf(ok, sizeof(ok), "%s", all);
  }
  c->bgtype = ok[0] - '0';
  c->fxlast = c->bgtype;
  snprintf(c->fxbag, sizeof(c->fxbag), "%s", ok + 1);
  hh_log("animated backgrounds: random effect: %s", c->bgtype == 2 ? "Ken Burns effect" : c->bgtype == 1 ? "zoom" : "video");
}

static volatile int g_start_wait; /* the start-up delay is running: the background starts when it is over */

static void *start_thread(void *arg) {
  (void)arg;
  pthread_mutex_lock(&g_lock);
  int on = g_cfg.on, delay = g_cfg.delay_ms;
  if (on && !g_cfg.noauto && g_cfg.rndfx) { /* Random effect on every start */
    pick_effect(&g_cfg);
    save_cfg();
  }
  if (on && g_cfg.noauto) {
    on = 0;
    hh_log("animated backgrounds: not started at start-up (switched off), Apply starts it");
  }
  pthread_mutex_unlock(&g_lock);
  if (on) {
    long long waited = (long long)(time(NULL) - g_hsm_start) * 1000;
    long long left = delay - waited;
    if (left > 0) {
      g_start_wait = 1;
      struct timespec ts = {(time_t)(left / 1000), (long)(left % 1000) * 1000000L};
      while (nanosleep(&ts, &ts) && errno == EINTR) {
      }
      g_start_wait = 0;
    }
    pthread_mutex_lock(&g_lock);
    int w = g_cfg.on ? who_runs() : -1;
    char note[360];
    start_note_path(note, sizeof(note));
    if (w == 0 && !access(note, F_OK)) {
      g_skipped = 1;
      hh_log("animated backgrounds: not started, the home screen crashed or froze soon after the last start");
      plat_notify("%s", nt("Home Screen Manager: The Animated Background did not start because the home screen crashed last time. Start it again manually."));
    } else if (w == 0) {
      write_text(note, "1\n");
      write_config();
      if (live_launch()) unlink(note); /* not started: nothing to watch */
    } else if (w == 2) {
      hh_log("animated backgrounds: not started, LiveShell is already running on its own");
    } else if (w == 1) {
      hh_log("animated backgrounds: already running");
    }
    pthread_mutex_unlock(&g_lock);
  }
  int tick = 10;
#ifdef HH_HOST
  if (getenv("HH_TEST_ANIM_TICK")) tick = atoi(getenv("HH_TEST_ANIM_TICK")); /* tests */
#endif
  for (;;) { /* the markers are written just before the copy stops */
    sleep((unsigned)(tick > 0 ? tick : 1));
    check_markers();
    char note[360];
    start_note_path(note, sizeof(note));
    if (!access(note, F_OK)) { /* the safety net: playing for a minute = this start went fine */
      int playing = 0;
      if (who_runs_playing(&playing) == 1 && (playing || g_cfg.bgtype)) { /* the zoom plays no video */
        time_t now = time(NULL);
        if (!g_play_since)
          g_play_since = now;
        else if (now - g_play_since >= ok_seconds()) {
          unlink(note);
          g_play_since = 0;
        }
      } else {
        g_play_since = 0;
      }
    }
  }
  return NULL;
}

/* The vignette as one picture (the home screen shows it over the background, its strength as the picture's
 * opacity): black at the edges and most in the corners, fading evenly all the way to the middle, which stays clear:
 * halfway between an edge and the middle it is 50 % dark at full strength (a soft S-curve, no crease in the middle).
 * Made once, small (256x144: the home screen's folder /system_tmp has no room for a full-size one); the home screen
 * stretches it to the whole screen, a soft gradient stays soft. */
static void write_vignette(void) {
  char path[400], tmp[420];
  static const char *old[2] = {"vignette_v1.png", "vignette_v2.png"}; /* earlier test builds' pictures */
  for (int i = 0; i < 2; i++) {
    snprintf(path, sizeof(path), "%s/%s", g_dir, old[i]);
    unlink(path);
  }
  snprintf(path, sizeof(path), "%s/vignette_v3.png", g_dir);
  struct stat st;
  if (stat(path, &st) == 0 && st.st_size > 0) return;
  const int W = 256, H = 144; /* about 14 KB: the earlier 18 KB one fitted, how much more room there is is unknown */
  const float S = 1920.0f / (float)W; /* screen pixels per picture pixel */
  uint8_t *px = calloc((size_t)W * H, 4);
  if (!px) return;
  for (int y = 0; y < H; y++) {
    float sy = ((float)y + 0.5f) * S, dy = sy < 1080.0f - sy ? sy : 1080.0f - sy;
    float ky = 1.0f - dy / 540.0f; /* 1 at the edge, 0 in the middle */
    float wy = ky > 0 ? ky * ky * (3.0f - 2.0f * ky) : 0;
    for (int x = 0; x < W; x++) {
      float sx = ((float)x + 0.5f) * S, dx = sx < 1920.0f - sx ? sx : 1920.0f - sx;
      float kx = 1.0f - dx / 960.0f;
      float wx = kx > 0 ? kx * kx * (3.0f - 2.0f * kx) : 0;
      float a = 1.0f - (1.0f - wx) * (1.0f - wy);
      px[((size_t)y * W + x) * 4 + 3] = (uint8_t)(a * 255.0f + 0.5f); /* black: only the alpha changes */
    }
  }
  unsigned char *png = NULL;
  size_t len = 0;
  int rc = img_encode_png(px, W, H, 4, &png, &len);
  free(px);
  if (rc != 0) return;
  snprintf(tmp, sizeof(tmp), "%s.tmp", path);
  FILE *f = fopen(tmp, "wb");
  int ok = f && fwrite(png, 1, len, f) == len;
  if (f) ok = (fclose(f) == 0) && ok;
  free(png);
  if (ok && rename(tmp, path) == 0) hh_log("animated backgrounds: vignette picture made (%zu bytes)", len);
  else unlink(tmp);
}

void animbg_init(const char *data_dir) {
  snprintf(g_dir, sizeof(g_dir), "%s/animated_backgrounds", data_dir);
  snprintf(g_vdir, sizeof(g_vdir), "%s/video", g_dir);
  snprintf(g_cfg_path, sizeof(g_cfg_path), "%s/hsm_settings.txt", g_dir);
  mkdir(g_dir, 0777);
  mkdir(g_vdir, 0777);
  write_vignette();
  load_cfg();
  srand((unsigned)time(NULL) ^ (unsigned)getpid()); /* Random effect on every start */
  g_hsm_start = time(NULL); /* the delay counts from Home Screen Manager's start */
}

static char g_appmeta[256];
void animbg_set_appmeta(const char *appmeta_dir) {
  snprintf(g_appmeta, sizeof(g_appmeta), "%s", appmeta_dir);
  snprintf(g_pdir, sizeof(g_pdir), "%s/hsm_animbg", appmeta_dir);
  snprintf(g_tdir, sizeof(g_tdir), "%s/pic_thumbs", g_dir);
}

void animbg_start(void) {
  pthread_t t;
  if (hh_thread(&t, start_thread, NULL, HH_STACK_BIG) == 0) pthread_detach(t);
}

/* ---- the menu ----------------------------------------------------------------------------------------------------- */
static void send_json(int fd, int status, strbuf_t *sb) {
  if (sb->oom) {
    http_send_text(fd, 500, "application/json", "{\"ok\":false,\"error\":\"out of memory\"}");
    return;
  }
  http_send(fd, status, "application/json", sb->data, sb->len, NULL);
}

static void send_error(int fd, int status, const char *msg) {
  hh_log("animated backgrounds: %s", msg);
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":false,\"error\":");
  sb_json_str(&sb, msg);
  sb_puts(&sb, "}");
  send_json(fd, status, &sb);
  sb_free(&sb);
}

static void state_json(strbuf_t *sb, int who, int playing) {
  char op[360];
  snprintf(op, sizeof(op), "%s/old_part", g_dir);
  int old_part = who == 1 && !access(op, F_OK); /* the copy reuses a part the real LiveShell left in the home screen */
  video_t v[MAX_VIDEOS];
  int nv = list_videos(v, MAX_VIDEOS);
  sb_printf(sb, "{\"ok\":true,\"on\":%s,\"delay_ms\":%d,\"random\":%s,\"autonext\":%d,\"menuhide\":%s,\"gamehide\":%s,\"noauto\":%s,\"rndfx\":%s,"
                "\"volume\":%d,\"dim\":%d,\"vignette\":%d,\"bgtype\":%d,\"zoomstr\":%d,\"zoomdur\":%d,\"running\":\"%s\",\"starting\":%s,\"rejoin\":%s,\"playing\":%s,\"old_part\":%s,\"skipped\":%s,\"available\":%s,\"max_videos\":%d,",
            g_cfg.on ? "true" : "false", g_cfg.delay_ms, g_cfg.random ? "true" : "false", g_cfg.autonext,
            g_cfg.menuhide ? "true" : "false", g_cfg.gamehide ? "true" : "false", g_cfg.noauto ? "true" : "false", g_cfg.rndfx ? "true" : "false", g_cfg.volume, g_cfg.dim, g_cfg.vignette, g_cfg.bgtype, g_cfg.zoomstr, g_cfg.zoomdur,
            who == 1 ? "ours" : who == 2 ? "other" : "no", g_start_wait ? "true" : "false", who == 1 && g_rejoin ? "true" : "false",
            playing ? "true" : "false", old_part ? "true" : "false", g_skipped ? "true" : "false", ANIM_ELF_LEN ? "true" : "false", MAX_VIDEOS);
  pic_t pics[MAX_PICS];
  int np = list_pics(pics, MAX_PICS);
  sb_printf(sb, "\"picmode\":%d,\"picrandom\":%s,\"picevery\":%d,\"fxevery\":%d,\"max_pics\":%d,\"pics\":[", g_cfg.picmode,
            g_cfg.picrandom ? "true" : "false", g_cfg.picevery, g_cfg.fxevery, MAX_PICS);
  for (int i = 0; i < np; i++) {
    sb_puts(sb, i ? "," : "");
    sb_json_str(sb, pics[i].name);
  }
  sb_puts(sb, "],\"videos\":[");
  for (int i = 0; i < nv; i++) {
    sb_puts(sb, i ? ",{\"name\":" : "{\"name\":");
    sb_json_str(sb, v[i].name);
    sb_printf(sb, ",\"size\":%lld}", v[i].size);
  }
  sb_puts(sb, "],\"users\":[");
  for (int i = 0; i < g_cfg.nusers; i++) {
    sb_printf(sb, "%s{\"id\":\"%s\",\"on\":%s,\"video\":", i ? "," : "", g_cfg.users[i].id, g_cfg.users[i].on ? "true" : "false");
    sb_json_str(sb, g_cfg.users[i].video);
    sb_puts(sb, ",\"pic\":");
    sb_json_str(sb, g_cfg.users[i].pic);
    sb_puts(sb, "}");
  }
  sb_puts(sb, "]}");
}

static void send_state(int fd) {
  int playing = 0;
  int who = who_runs_playing(&playing);
  strbuf_t sb;
  sb_init(&sb);
  pthread_mutex_lock(&g_lock);
  state_json(&sb, who, playing);
  pthread_mutex_unlock(&g_lock);
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

void animbg_get(int fd) { send_state(fd); }

void animbg_usb_list(int fd) {
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true,\"videos\":");
  if (usbpics_list_video_json(&sb)) {
    sb_free(&sb);
    send_error(fd, 500, "Couldn't look at the USB drives.");
    return;
  }
  sb_puts(&sb, "}");
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

/* the checks before a video is added: the count, its size and the space left */
static int room_for(int fd, const char *name, unsigned long long size) {
  video_t v[MAX_VIDEOS + 1];
  char err[200];
  if (list_videos(v, MAX_VIDEOS + 1) >= MAX_VIDEOS) {
    snprintf(err, sizeof(err), "You already have %d videos, the most there can be. Remove one first.", MAX_VIDEOS);
    send_error(fd, 409, err);
    return 0;
  }
  if (video_exists(name)) {
    send_error(fd, 409, "There is already a video with this name. Remove it first or rename the file.");
    return 0;
  }
  if (size == 0 || size > MAX_VIDEO_BYTES) {
    send_error(fd, 413, "A video can be up to 300 MB.");
    return 0;
  }
  long long fr = free_bytes();
  if (fr >= 0 && (unsigned long long)fr < size + MIN_FREE_BYTES) {
    send_error(fd, 507, "There isn't enough free space on the console. At least 2 GB have to stay free after the video is added.");
    return 0;
  }
  return 1;
}

/* the new file is checked, then put in place under its name (or removed). 0 if it was added (the caller answers with
 * the state, outside the lock), otherwise the error was sent. */
static int finish_add(int fd, const char *part, const char *name) {
  char why[200] = "";
  if (animbg_check_video(part, why, sizeof(why))) {
    unlink(part);
    send_error(fd, 400, why);
    return -1;
  }
  char dst[512];
  snprintf(dst, sizeof(dst), "%s/%s", g_vdir, name);
  if (rename(part, dst)) {
    unlink(part);
    send_error(fd, 500, "The video couldn't be saved.");
    return -1;
  }
  hh_log("animated backgrounds: video added: %s", name);
  return 0;
}

void animbg_upload(int fd, http_req_t *r) {
  char raw[300] = "", name[NAME_MAX_LEN + 8];
  http_query_get(r->query, "name", raw, sizeof(raw));
  clean_name(raw[0] ? raw : "video.mp4", name, sizeof(name));
  pthread_mutex_lock(&g_lock);
  int ok = room_for(fd, name, r->content_length > 0 ? (unsigned long long)r->content_length : 0);
  pthread_mutex_unlock(&g_lock);
  if (!ok) return; /* the rest of the body is not read: the connection closes */
  char part[512];
  snprintf(part, sizeof(part), "%s/%s.part", g_dir, name);
  int out = open(part, O_WRONLY | O_CREAT | O_TRUNC, 0666);
  if (out < 0) {
    send_error(fd, 500, "The video couldn't be saved.");
    return;
  }
  int rc = http_read_body_to_fd(fd, r, out, MAX_VIDEO_BYTES);
  if (close(out)) rc = -1;
  if (rc) {
    unlink(part);
    send_error(fd, rc == -2 ? 413 : 400, rc == -2 ? "A video can be up to 300 MB." : "The video didn't arrive completely. Try again.");
    return;
  }
  pthread_mutex_lock(&g_lock);
  int added = finish_add(fd, part, name) == 0;
  pthread_mutex_unlock(&g_lock);
  if (added) send_state(fd);
}

void animbg_usb(int fd, http_req_t *r) {
  char path[1024] = "", name[NAME_MAX_LEN + 8];
  http_query_get(r->query, "path", path, sizeof(path));
  struct stat st;
  if (!usbpics_valid_video_path(path) || stat(path, &st) || !S_ISREG(st.st_mode)) {
    send_error(fd, 404, "That video isn't on the USB drive any more. Plug the drive back in and try again.");
    return;
  }
  clean_name(path, name, sizeof(name));
  pthread_mutex_lock(&g_lock);
  int ok = room_for(fd, name, (unsigned long long)st.st_size);
  pthread_mutex_unlock(&g_lock);
  if (!ok) return;
  char part[512];
  snprintf(part, sizeof(part), "%s/%s.part", g_dir, name);
  int in = open(path, O_RDONLY), out = in < 0 ? -1 : open(part, O_WRONLY | O_CREAT | O_TRUNC, 0666);
  enum { BUF = 256 * 1024 };
  unsigned char *buf = malloc(BUF);
  int bad = in < 0 || out < 0 || !buf;
  while (!bad) {
    ssize_t n = read(in, buf, BUF);
    if (n < 0 && errno == EINTR) continue;
    if (n < 0) bad = 1;
    if (n <= 0) break;
    for (ssize_t o = 0; o < n && !bad;) {
      ssize_t w = write(out, buf + o, (size_t)(n - o));
      if (w < 0 && errno == EINTR) continue;
      if (w <= 0) bad = 1;
      else o += w;
    }
  }
  free(buf);
  if (in >= 0) close(in);
  if (out >= 0 && close(out)) bad = 1;
  if (bad) {
    unlink(part);
    send_error(fd, 500, "The video couldn't be copied from the USB drive.");
    return;
  }
  pthread_mutex_lock(&g_lock);
  int added = finish_add(fd, part, name) == 0;
  pthread_mutex_unlock(&g_lock);
  if (added) send_state(fd);
}

void animbg_remove(int fd, http_req_t *r) {
  char name[NAME_MAX_LEN + 8] = "";
  http_query_get(r->query, "name", name, sizeof(name));
  pthread_mutex_lock(&g_lock);
  if (!video_exists(name)) {
    pthread_mutex_unlock(&g_lock);
    send_error(fd, 404, "That video isn't there any more.");
    return;
  }
  int removed = 0;
  if (who_runs() == 1) { /* running: LiveShell removes it itself (it moves off a video that is playing) */
    int idx = live_index(name);
    char q[64];
    snprintf(q, sizeof(q), "/api/delete?i=%d", idx);
    removed = idx >= 0 && live_call(q) == 200 && !video_exists(name);
  }
  if (!removed) {
    char p[512];
    snprintf(p, sizeof(p), "%s/%s", g_vdir, name);
    unlink(p);
  }
  int changed = 0;
  for (int i = 0; i < g_cfg.nusers; i++)
    if (!strcmp(g_cfg.users[i].video, name)) g_cfg.users[i].video[0] = '\0', changed = 1;
  if (changed) save_cfg();
  hh_log("animated backgrounds: video removed: %s", name);
  pthread_mutex_unlock(&g_lock);
  send_state(fd);
}

/* POST /api/anim/pic_add: the picture is the body (cropped in the menu), or ?usb=<path> for one on a USB drive as it
 * is. Saved as a 1920x1080 PNG (cropped to 16:9 from the middle if it isn't), plus a small copy for the menu. */
void animbg_pic_add(int fd, http_req_t *r) {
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
  } else {
    int rc = http_read_body(fd, r, &body, &len, USBPIC_MAX_BYTES);
    if (rc) {
      send_error(fd, rc == -2 ? 413 : 400, "Send a PNG, JPG, BMP, GIF or TGA picture (up to 32 MB).");
      return;
    }
  }
  pic_t p[MAX_PICS + 1];
  pthread_mutex_lock(&g_lock);
  if (list_pics(p, MAX_PICS + 1) >= MAX_PICS) {
    pthread_mutex_unlock(&g_lock);
    free(body);
    char err[120];
    snprintf(err, sizeof(err), "You already have %d wallpapers, the most there can be. Remove one first.", MAX_PICS);
    send_error(fd, 409, err);
    return;
  }
  uint8_t *rgba = icon_load_cover(body, len, 1920, 1080);
  uint8_t *small = rgba ? icon_load_cover(body, len, 320, 180) : NULL;
  free(body);
  unsigned char *png = NULL, *jpg = NULL;
  size_t plen = 0, jlen = 0;
  int bad = !rgba || !small;
  if (!bad) { /* no see-through parts: RGB */
    for (size_t i = 0, n = (size_t)1920 * 1080; i < n; i++) memmove(rgba + i * 3, rgba + i * 4, 3);
    bad = img_encode_png(rgba, 1920, 1080, 3, &png, &plen) || img_encode_jpg(small, 320, 180, 85, &jpg, &jlen);
  }
  free(rgba);
  free(small);
  char name[PIC_NAME_LEN + 1] = "", path[512] = "", tmp[530], th[512] = "";
  if (!bad) {
    mkdir(g_appmeta, 0777); /* there on the console; the tests' stand-in may not have it yet */
    mkdir(g_pdir, 0777);
    mkdir(g_tdir, 0777);
    for (int k = 1; k < 1000 && !name[0]; k++) {
      char nm[PIC_NAME_LEN + 1];
      snprintf(nm, sizeof(nm), "wall_%ld_%d.png", (long)time(NULL), k);
      if (!pic_exists(nm)) snprintf(name, sizeof(name), "%s", nm);
    }
    snprintf(path, sizeof(path), "%s/%s", g_pdir, name);
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    snprintf(th, sizeof(th), "%s/%s.jpg", g_tdir, name);
    FILE *f = name[0] ? fopen(tmp, "wb") : NULL;
    int ok = f && fwrite(png, 1, plen, f) == plen;
    if (f) ok = (fclose(f) == 0) && ok;
    if (ok) ok = rename(tmp, path) == 0;
    else unlink(tmp);
    FILE *t = ok ? fopen(th, "wb") : NULL;
    if (t) {
      fwrite(jpg, 1, jlen, t);
      fclose(t);
    }
    bad = !ok;
  }
  free(png);
  free(jpg);
  if (bad) {
    pthread_mutex_unlock(&g_lock);
    send_error(fd, 400, "The picture couldn't be read or saved. Use a PNG, JPG, BMP, GIF or TGA picture.");
    return;
  }
  hh_log("animated backgrounds: wallpaper added: %s (%zu bytes)", name, plen);
  pthread_mutex_unlock(&g_lock);
  send_state(fd);
}

/* GET /api/anim/pic_thumb?name=: the small copy of a wallpaper for the menu */
void animbg_pic_thumb(int fd, const char *query) {
  char name[PIC_NAME_LEN + 8] = "", p[512];
  http_query_get(query, "name", name, sizeof(name));
  if (!pic_name_ok(name)) {
    send_error(fd, 404, "No such wallpaper.");
    return;
  }
  snprintf(p, sizeof(p), "%s/%s.jpg", g_tdir, name);
  FILE *f = fopen(p, "rb");
  if (!f) {
    send_error(fd, 404, "No such wallpaper.");
    return;
  }
  unsigned char buf[65536];
  size_t n = fread(buf, 1, sizeof(buf), f);
  fclose(f);
  http_send(fd, 200, "image/jpeg", (const char *)buf, n, "Cache-Control: max-age=86400\r\n");
}

/* the running copy gets the users' wallpapers again (with the zoom settings, which carry the signed-in user's one) */
static void pass_zoom(void) {
  write_userpic();
  char q[96];
  snprintf(q, sizeof(q), "/api/zoom?s=%d&d=%d&m=%d", g_cfg.zoomstr, g_cfg.zoomdur, g_cfg.bgtype == 2 ? 100 : 0);
  live_call(q);
}

static void pic_delete(const char *name) {
  char p[512];
  snprintf(p, sizeof(p), "%s/%s", g_pdir, name);
  unlink(p);
  snprintf(p, sizeof(p), "%s/%s.jpg", g_tdir, name);
  unlink(p);
  for (int i = 0; i < g_cfg.nusers; i++)
    if (!strcmp(g_cfg.users[i].pic, name)) g_cfg.users[i].pic[0] = '\0';
}

/* POST /api/anim/pic_remove?name= */
void animbg_pic_remove(int fd, http_req_t *r) {
  char name[PIC_NAME_LEN + 8] = "";
  http_query_get(r->query, "name", name, sizeof(name));
  pthread_mutex_lock(&g_lock);
  if (!pic_exists(name)) {
    pthread_mutex_unlock(&g_lock);
    send_error(fd, 404, "That wallpaper isn't there any more.");
    return;
  }
  pic_delete(name);
  pic_t p[MAX_PICS];
  if (!list_pics(p, MAX_PICS)) g_cfg.picmode = 0; /* none left: the tiles' own wallpapers again */
  save_cfg();
  if (g_cfg.on && g_cfg.bgtype && who_runs() == 1) pass_zoom(); /* the copy moves off a wallpaper that is gone */
  hh_log("animated backgrounds: wallpaper removed: %s", name);
  pthread_mutex_unlock(&g_lock);
  send_state(fd);
}

/* A game started or closed, or a folder was opened: with the wallpaper timer run out, a new random wallpaper (shown
 * when the home screen is in front again). Called from the watch, which notices these. */
void animbg_pic_moment(void) {
  pthread_mutex_lock(&g_lock);
  const char *u = getenv("HH_TIMER_UNIT_S"); /* tests: seconds in a timer "minute" */
  time_t unit = u && atoi(u) > 0 ? (time_t)atoi(u) : 60;
  /* the effect timer comes first: a new effect brings a new random wallpaper with it (and that timer starts again) */
  if (g_cfg.on && g_cfg.rndfx && g_cfg.fxevery > 0 && time(NULL) - g_fx_last >= (time_t)g_cfg.fxevery * unit &&
      who_runs() == 1) {
    anim_cfg_t old = g_cfg;
    pick_effect(&g_cfg);
    save_cfg();
    push_settings(&old);
    hh_log("animated backgrounds: the effect timer (%d min) has run out: a new random effect", g_cfg.fxevery);
  } else if (g_cfg.on && g_cfg.bgtype && g_cfg.picmode && g_cfg.picrandom && g_cfg.picevery > 0 &&
      time(NULL) - g_pic_last >= (time_t)g_cfg.picevery * unit && who_runs() == 1) {
    pass_zoom();
    hh_log("animated backgrounds: the wallpaper timer (%d min) has run out: a new random wallpaper", g_cfg.picevery);
  }
  pthread_mutex_unlock(&g_lock);
}

/* POST /api/anim/pic_original: the effect is on the tiles' own wallpapers again; the uploaded wallpapers stay in the
 * list for later (one is removed with its own button) */
void animbg_pic_original(int fd, http_req_t *r) {
  (void)r;
  pthread_mutex_lock(&g_lock);
  g_cfg.picmode = 0;
  save_cfg();
  if (g_cfg.on && g_cfg.bgtype && who_runs() == 1) pass_zoom();
  hh_log("animated backgrounds: the tiles' own wallpapers are used again (the uploaded ones are kept)");
  pthread_mutex_unlock(&g_lock);
  send_state(fd);
}

static int qint(const char *query, const char *key, int *out) {
  char v[32];
  if (http_query_get(query, key, v, sizeof(v))) return 0;
  *out = atoi(v);
  return 1;
}

/* The sliders (sound, dim, vignette) while the video plays: passed on at once and saved, no Apply. */
void animbg_look(int fd, http_req_t *r) {
  int playing = 0, v;
  if (who_runs_playing(&playing) != 1 || !(playing || g_cfg.bgtype)) { /* the zoom plays no video */
    send_error(fd, 409, g_cfg.bgtype == 2 ? "Background properties can only be changed once the Ken Burns effect is enabled."
                        : g_cfg.bgtype == 1 ? "Background properties can only be changed once the zoom is enabled."
                                          : "Background properties can only be changed once the video is playing.");
    return;
  }
  char q[64];
  pthread_mutex_lock(&g_lock);
  if (qint(r->query, "volume", &v)) {
    g_cfg.volume = clampi(v, 0, 100);
    snprintf(q, sizeof(q), "/api/volume?v=%d", g_cfg.volume);
    live_call(q);
  }
  if (qint(r->query, "dim", &v)) {
    g_cfg.dim = clampi(v, 0, 80);
    snprintf(q, sizeof(q), "/api/dim?v=%d", g_cfg.dim);
    live_call(q);
  }
  if (qint(r->query, "vignette", &v)) {
    g_cfg.vignette = clampi(v, 0, 100) / 5 * 5;
    snprintf(q, sizeof(q), "/api/look?k=vignette&v=%d", g_cfg.vignette);
    live_call(q);
  }
  int zs = 0, zd = 0;
  if (qint(r->query, "zoomstr", &v)) g_cfg.zoomstr = clampi(v, 5, 30), zs = 1;
  if (qint(r->query, "zoomdur", &v)) g_cfg.zoomdur = clampi(v, 1500, 20000), zd = 1;
  if (zs || zd) {
    snprintf(q, sizeof(q), "/api/zoom?s=%d&d=%d&m=%d", g_cfg.zoomstr, g_cfg.zoomdur, g_cfg.bgtype == 2 ? 100 : 0);
    live_call(q);
  }
  int bad = save_cfg();
  pthread_mutex_unlock(&g_lock);
  if (bad) {
    send_error(fd, 500, "The settings couldn't be saved.");
    return;
  }
  strbuf_t sb;
  sb_init(&sb);
  sb_puts(&sb, "{\"ok\":true}");
  send_json(fd, 200, &sb);
  sb_free(&sb);
}

void animbg_apply(int fd, http_req_t *r) {
  anim_cfg_t c = g_cfg;
  int v;
  if (qint(r->query, "on", &v)) c.on = v ? 1 : 0;
  if (qint(r->query, "delay_ms", &v)) {
    if (!delay_ok(v)) {
      send_error(fd, 400, "Choose one of the delays in the list.");
      return;
    }
    c.delay_ms = v;
  }
  if (qint(r->query, "random", &v)) c.random = v ? 1 : 0;
  if (qint(r->query, "autonext", &v)) c.autonext = clampi(v, 0, 2);
  if (qint(r->query, "menuhide", &v)) c.menuhide = v ? 1 : 0;
  if (qint(r->query, "gamehide", &v)) c.gamehide = v ? 1 : 0;
  if (qint(r->query, "noauto", &v)) c.noauto = v ? 1 : 0;
  if (qint(r->query, "rndfx", &v)) c.rndfx = v ? 1 : 0;
  if (qint(r->query, "volume", &v)) c.volume = clampi(v, 0, 100);
  if (qint(r->query, "dim", &v)) c.dim = clampi(v, 0, 80);
  if (qint(r->query, "vignette", &v)) c.vignette = clampi(v, 0, 100) / 5 * 5;
  if (qint(r->query, "bgtype", &v)) c.bgtype = clampi(v, 0, 2);
  if (qint(r->query, "zoomstr", &v)) c.zoomstr = clampi(v, 5, 30);
  if (qint(r->query, "zoomdur", &v)) c.zoomdur = clampi(v, 1500, 20000);
  if (qint(r->query, "picmode", &v)) c.picmode = v ? 1 : 0;
  if (qint(r->query, "picrandom", &v)) c.picrandom = v ? 1 : 0;
  if (qint(r->query, "picevery", &v)) c.picevery = pic_every_ok(v);
  if (qint(r->query, "fxevery", &v)) c.fxevery = pic_every_ok(v);
  char users[MAX_USERS * (NAME_MAX_LEN + 24)];
  if (!http_query_get(r->query, "users", users, sizeof(users))) {
    /* users=<id>:<on>:<video>|<id>:<on>:<video>... (video names have no | or :) */
    c.nusers = 0;
    for (char *save = NULL, *it = strtok_r(users, "|", &save); it && c.nusers < MAX_USERS; it = strtok_r(NULL, "|", &save)) {
      char id[16] = "";
      int on = 1, used = 0;
      if (sscanf(it, "%15[0-9]:%d:%n", id, &on, &used) < 2 || used <= 0) continue;
      anim_user_t *u = &c.users[c.nusers++];
      snprintf(u->id, sizeof(u->id), "%s", id);
      u->on = on ? 1 : 0;
      snprintf(u->video, sizeof(u->video), "%s", name_ok(it + used) ? it + used : "");
      for (int k = 0; k < g_cfg.nusers; k++) /* the wallpaper pick stays unless pics= below changes it */
        if (!strcmp(g_cfg.users[k].id, id)) {
          snprintf(u->pic, sizeof(u->pic), "%s", g_cfg.users[k].pic);
          memcpy(u->picseen, g_cfg.users[k].picseen, sizeof(u->picseen)); /* where they are in the random round */
          memcpy(u->piclast, g_cfg.users[k].piclast, sizeof(u->piclast));
        }
    }
  }
  char picsq[MAX_USERS * (PIC_NAME_LEN + 20)];
  if (!http_query_get(r->query, "pics", picsq, sizeof(picsq))) {
    /* pics=<id>:<picture>|<id>:<picture>... */
    for (char *save = NULL, *it = strtok_r(picsq, "|", &save); it; it = strtok_r(NULL, "|", &save)) {
      char id[16] = "", nm[PIC_NAME_LEN + 1] = "";
      if (sscanf(it, "%15[0-9]:%40s", id, nm) < 1) continue;
      for (int k = 0; k < c.nusers; k++)
        if (!strcmp(c.users[k].id, id)) snprintf(c.users[k].pic, sizeof(c.users[k].pic), "%s", pic_name_ok(nm) ? nm : "");
    }
  }
  pthread_mutex_lock(&g_lock);
  video_t vids[MAX_VIDEOS];
  if (c.on && c.rndfx) pick_effect(&c); /* Random effect on every start: Apply picks one too */
  if (c.on && !c.bgtype && !list_videos(vids, MAX_VIDEOS)) { /* the zoom needs no video */
    pthread_mutex_unlock(&g_lock);
    send_error(fd, 409, "Add a video first.");
    return;
  }
  pic_t pk[MAX_PICS];
  if (c.on && c.bgtype && c.picmode && !list_pics(pk, MAX_PICS)) {
    pthread_mutex_unlock(&g_lock);
    send_error(fd, 409, "Add a wallpaper first.");
    return;
  }
  int who = who_runs();
  if (c.on && who == 2) {
    pthread_mutex_unlock(&g_lock);
    send_error(fd, 409, "LiveShell is already running. Stop it or restart the console to use Animated Backgrounds.");
    return;
  }
  anim_cfg_t old = g_cfg;
  g_cfg = c;
  if (save_cfg()) {
    pthread_mutex_unlock(&g_lock);
    send_error(fd, 500, "The settings couldn't be saved.");
    return;
  }
  if (c.on && who == 1) {
    push_settings(&old);
    hh_log("animated backgrounds: settings passed on");
  } else if (c.on && who == 0) {
    char note[360];
    start_note_path(note, sizeof(note));
    write_text(note, "1\n"); /* the safety net, as at HSM's own start */
    g_skipped = 0;
    write_config();
    if (live_launch()) {
      unlink(note);
      pthread_mutex_unlock(&g_lock);
      send_error(fd, 503, "Animated Backgrounds couldn't be started: the ELF loader on port 9021 doesn't answer.");
      return;
    }
  } else if (!c.on && who == 1) {
    live_call("/api/shutdown"); /* it stops and the home screen restarts once (its module leaves it) */
    hh_log("animated backgrounds: stopped");
  }
  pthread_mutex_unlock(&g_lock);
  send_state(fd);
}

/* Disable background: only the video goes off, every setting stays (Apply switches it back on as it was). */
/* The copy's mark in the home screen (the real LiveShell's has the same path). */
static const char *marker_path(void) {
  const char *t = getenv("HH_TEST_LS_MARKER");
  return t ? t : "/system_tmp/liveshell/injected";
}

void animbg_off(int fd, http_req_t *r) {
  (void)r;
  pthread_mutex_lock(&g_lock);
  /* the stop note first: the copy also stops by itself when it sees it, even if its web part doesn't answer */
  char stop[360];
  snprintf(stop, sizeof(stop), "%s/stop_now", g_dir);
  write_text(stop, "1\n");
  int stopped = 0;
  if (who_runs() == 1 && live_call("/api/shutdown") == 200) {
    stopped = 1;
    hh_log("animated backgrounds: stopped");
  }
  if (!stopped && !access(marker_path(), F_OK)) {
    /* a part is still in the home screen but nothing confirmed the stop: refresh the home screen ourselves */
    hh_log("animated backgrounds: the stop was not confirmed, the home screen is refreshed instead");
    int old = plat_shellui_pid();
    if (!plat_reload_shellui()) font_shell_restarted(old);
  }
  g_cfg.on = 0;
  g_skipped = 0;
  {
    char note[360];
    start_note_path(note, sizeof(note));
    unlink(note); /* off on purpose: nothing to guard */
  }
  int bad = save_cfg();
  pthread_mutex_unlock(&g_lock);
  if (bad) {
    send_error(fd, 500, "The settings couldn't be saved.");
    return;
  }
  send_state(fd);
}

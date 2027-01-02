#include "usbpics.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "icons.h"
#include "sha256.h"

#define MAX_PICS    400
#define MAX_VISITS  6000  /* directory entries looked at per scan */
#define MAX_DEPTH   4  /* reaches PS5/CREATE/Screenshots/<game>/ */
#define THUMB_SIZE  192

static char g_fmt[256] = "/mnt/usb%d";
static char g_cache[256];
static char g_local[256]; /* pictures folder on internal storage (for FTP) */

/* previews are small, but don't let them pile up forever: when there are more than 600 files or they
 * take more than 40 MB, the oldest ones go first until 75% of that is left */
typedef struct {
  char name[64];
  time_t mtime;
  off_t size;
} thumb_t;

static int thumb_older(const void *a, const void *b) {
  const thumb_t *x = a, *y = b;
  return x->mtime < y->mtime ? -1 : x->mtime > y->mtime;
}

static void prune_cache(void) {
  enum { MAX_FILES = 600, MAX_BYTES = 40 * 1024 * 1024, KEEP_PCT = 75, CAP = 5000 };
  DIR *d = opendir(g_cache);
  if (!d) return;
  thumb_t *list = malloc(sizeof(*list) * CAP);
  if (!list) {
    closedir(d);
    return;
  }
  int n = 0;
  long long total = 0;
  struct dirent *e;
  while ((e = readdir(d)) && n < CAP) {
    if (e->d_name[0] == '.') continue;
    char p[600];
    struct stat st;
    if ((size_t)snprintf(p, sizeof(p), "%s/%s", g_cache, e->d_name) >= sizeof(p) || stat(p, &st)) continue;
    snprintf(list[n].name, sizeof(list[n].name), "%.63s", e->d_name);
    list[n].mtime = st.st_mtime;
    list[n].size = st.st_size;
    total += st.st_size;
    n++;
  }
  closedir(d);
  if (n > MAX_FILES || total > MAX_BYTES) {
    qsort(list, (size_t)n, sizeof(*list), thumb_older);
    long long keep_bytes = (long long)MAX_BYTES * KEEP_PCT / 100;
    int keep_files = MAX_FILES * KEEP_PCT / 100, left = n;
    for (int i = 0; i < n && (left > keep_files || total > keep_bytes); i++) {
      char p[600];
      if ((size_t)snprintf(p, sizeof(p), "%s/%s", g_cache, list[i].name) < sizeof(p) && !unlink(p)) {
        left--;
        total -= list[i].size;
      }
    }
  }
  free(list);
}

void usbpics_init(const char *usb_fmt, const char *cache_dir, const char *local_dir) {
  snprintf(g_fmt, sizeof(g_fmt), "%s", usb_fmt);
  snprintf(g_cache, sizeof(g_cache), "%s", cache_dir);
  snprintf(g_local, sizeof(g_local), "%s", local_dir ? local_dir : "");
  if (g_local[0]) mkdir(g_local, 0777);
  prune_cache();
}

/* root i: 0..7 = USB drives, 8 = internal pictures folder */
#define N_ROOTS 9
static int root_path(int i, char *out, size_t n) {
  if (i < 8) {
    if ((size_t)snprintf(out, n, g_fmt, i) >= n) out[0] = '\0';
  }
  else snprintf(out, n, "%s", g_local);
  return out[0] ? 0 : -1;
}

static int is_picture_name(const char *name) {
  static const char *const ext[] = {".png", ".jpg", ".jpeg", ".bmp", ".gif", ".tga"};
  if (name[0] == '.') return 0; /* "._x.jpg" files macOS leaves behind */
  const char *dot = strrchr(name, '.');
  if (!dot) return 0;
  for (size_t i = 0; i < sizeof(ext) / sizeof(ext[0]); i++)
    if (!strcasecmp(dot, ext[i])) return 1;
  return 0;
}

static int is_audio_name(const char *name) {
  static const char *const ext[] = {".mp3", ".wav"};
  if (name[0] == '.') return 0;
  const char *dot = strrchr(name, '.');
  if (!dot) return 0;
  for (size_t i = 0; i < sizeof(ext) / sizeof(ext[0]); i++)
    if (!strcasecmp(dot, ext[i])) return 1;
  return 0;
}

static int is_font_name(const char *name) {
  static const char *const ext[] = {".ttf", ".otf"};
  if (name[0] == '.') return 0;
  const char *dot = strrchr(name, '.');
  if (!dot) return 0;
  for (size_t i = 0; i < sizeof(ext) / sizeof(ext[0]); i++)
    if (!strcasecmp(dot, ext[i])) return 1;
  return 0;
}

static int is_video_name(const char *name) {
  if (name[0] == '.') return 0;
  const char *dot = strrchr(name, '.');
  return dot && !strcasecmp(dot, ".mp4");
}

/* kind of file: 0 pictures, 1 songs, 2 fonts, 3 videos (Animated Backgrounds) */
static int kind_name_ok(const char *name, int kind) {
  return kind == 1 ? is_audio_name(name) : kind == 2 ? is_font_name(name) : kind == 3 ? is_video_name(name) : is_picture_name(name);
}
static unsigned long long kind_max(int kind) {
  return kind == 1 ? USBAUDIO_MAX_BYTES : kind == 2 ? USBFONT_MAX_BYTES : kind == 3 ? USBVIDEO_MAX_BYTES : USBPIC_MAX_BYTES;
}

static int skip_dir(const char *name) {
  return name[0] == '.' || name[0] == '$' || !strcasecmp(name, "System Volume Information");
}

static int valid_path(const char *path, int kind) {
  if (!path || strstr(path, "..") || strstr(path, "//")) return 0;
  const char *slash = strrchr(path, '/');
  if (!slash || !kind_name_ok(slash + 1, kind)) return 0;
  for (int i = 0; i < N_ROOTS; i++) {
    char root[256];
    if (root_path(i, root, sizeof(root))) continue;
    size_t n = strlen(root);
    if (strncmp(path, root, n) == 0 && path[n] == '/') return 1;
  }
  return 0;
}

int usbpics_valid_path(const char *path) { return valid_path(path, 0); }
int usbpics_valid_audio_path(const char *path) { return valid_path(path, 1); }
int usbpics_valid_font_path(const char *path) { return valid_path(path, 2); }
int usbpics_valid_video_path(const char *path) { return valid_path(path, 3); }

typedef struct {
  strbuf_t *sb;
  int count, visits;
  size_t root_len;
  const char *label; /* shown for pictures in the top folder of this root */
  int audio;         /* what to list: 0 pictures, 1 songs (mp3, wav), 2 fonts (ttf, otf), 3 videos (mp4) */
} scan_t;

static void scan_dir(scan_t *s, const char *dir, int depth) {
  DIR *d = opendir(dir);
  if (!d) return;
  struct dirent *e;
  while ((e = readdir(d)) && s->count < MAX_PICS && s->visits < MAX_VISITS) {
    s->visits++;
    if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
    char p[768];
    if ((size_t)snprintf(p, sizeof(p), "%s/%s", dir, e->d_name) >= sizeof(p)) continue;
    struct stat st;
    if (stat(p, &st)) continue;
    if (S_ISDIR(st.st_mode)) {
      if (depth < MAX_DEPTH && !skip_dir(e->d_name)) scan_dir(s, p, depth + 1);
      continue;
    }
    if (!S_ISREG(st.st_mode) || !kind_name_ok(e->d_name, s->audio) || st.st_size <= 0 || (unsigned long long)st.st_size > kind_max(s->audio))
      continue;
    sb_puts(s->sb, s->count ? ",{\"path\":" : "{\"path\":");
    sb_json_str(s->sb, p);
    sb_puts(s->sb, ",\"name\":");
    sb_json_str(s->sb, e->d_name);
    sb_puts(s->sb, ",\"folder\":");
    if (depth == 0) {
      sb_json_str(s->sb, s->label);
    } else if (s->label[0]) {
      char where[600];
      snprintf(where, sizeof(where), "%s/%s", s->label, dir + s->root_len + 1);
      sb_json_str(s->sb, where);
    } else {
      sb_json_str(s->sb, dir + s->root_len + 1);
    }
    sb_printf(s->sb, ",\"size\":%lld}", (long long)st.st_size);
    s->count++;
  }
  closedir(d);
}

static int list_json(strbuf_t *sb, int audio) {
  sb_puts(sb, "[");
  scan_t s = {sb, 0, 0, 0, "", audio};
  for (int i = 0; i < N_ROOTS; i++) {
    char root[256];
    struct stat st;
    if (root_path(i, root, sizeof(root)) || stat(root, &st) || !S_ISDIR(st.st_mode)) continue;
    s.root_len = strlen(root);
    s.label = i < 8 ? "" : "PS5 storage";
    scan_dir(&s, root, 0);
  }
  sb_puts(sb, "]");
  return sb->oom ? -1 : 0;
}

int usbpics_list_json(strbuf_t *sb) { return list_json(sb, 0); }
int usbpics_list_audio_json(strbuf_t *sb) { return list_json(sb, 1); }
int usbpics_list_font_json(strbuf_t *sb) { return list_json(sb, 2); }
int usbpics_list_video_json(strbuf_t *sb) { return list_json(sb, 3); }

int usbpics_read_font(const char *path, unsigned char **buf, size_t *len) {
  *buf = NULL;
  *len = 0;
  if (!usbpics_valid_font_path(path)) return -1;
  struct stat st;
  if (stat(path, &st) || !S_ISREG(st.st_mode) || st.st_size <= 0 || (unsigned long long)st.st_size > USBFONT_MAX_BYTES) return -1;
  FILE *f = fopen(path, "rb");
  if (!f) return -1;
  unsigned char *b = malloc((size_t)st.st_size);
  if (!b) {
    fclose(f);
    return -1;
  }
  size_t n = fread(b, 1, (size_t)st.st_size, f);
  fclose(f);
  if (n != (size_t)st.st_size) {
    free(b);
    return -1;
  }
  *buf = b;
  *len = n;
  return 0;
}

int usbpics_read_audio(const char *path, unsigned char **buf, size_t *len) {
  *buf = NULL;
  *len = 0;
  if (!usbpics_valid_audio_path(path)) return -1;
  struct stat st;
  if (stat(path, &st) || !S_ISREG(st.st_mode) || st.st_size <= 0 || (unsigned long long)st.st_size > USBAUDIO_MAX_BYTES) return -1;
  FILE *f = fopen(path, "rb");
  if (!f) return -1;
  unsigned char *b = malloc((size_t)st.st_size);
  if (!b) {
    fclose(f);
    return -1;
  }
  size_t n = fread(b, 1, (size_t)st.st_size, f);
  fclose(f);
  if (n != (size_t)st.st_size) {
    free(b);
    return -1;
  }
  *buf = b;
  *len = n;
  return 0;
}

int usbpics_read(const char *path, unsigned char **buf, size_t *len) {
  *buf = NULL;
  *len = 0;
  if (!usbpics_valid_path(path)) return -1;
  struct stat st;
  if (stat(path, &st) || !S_ISREG(st.st_mode) || st.st_size <= 0 ||
      (unsigned long long)st.st_size > USBPIC_MAX_BYTES)
    return -1;
  FILE *f = fopen(path, "rb");
  if (!f) return -1;
  unsigned char *b = malloc((size_t)st.st_size);
  if (!b) {
    fclose(f);
    return -1;
  }
  size_t n = fread(b, 1, (size_t)st.st_size, f);
  fclose(f);
  if (n != (size_t)st.st_size) {
    free(b);
    return -1;
  }
  *buf = b;
  *len = n;
  return 0;
}

int usbpics_thumb(const char *path, unsigned char **png, size_t *len) {
  *png = NULL;
  *len = 0;
  if (!usbpics_valid_path(path)) return -1;
  struct stat st;
  if (stat(path, &st)) return -1;

  /* cache key: path + size + modification time */
  char key[900], hex[65], cpath[400];
  snprintf(key, sizeof(key), "%s|%lld|%lld", path, (long long)st.st_size, (long long)st.st_mtime);
  sha256_hex(key, strlen(key), hex);
  snprintf(cpath, sizeof(cpath), "%s/%.32s.png", g_cache, hex);
  FILE *f = fopen(cpath, "rb");
  if (f) {
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz > 0 && sz < 4 * 1024 * 1024 && (*png = malloc((size_t)sz))) {
      *len = fread(*png, 1, (size_t)sz, f);
      fclose(f);
      if (*len == (size_t)sz) return 0;
      free(*png);
      *png = NULL;
    } else {
      fclose(f);
    }
  }

  unsigned char *img;
  size_t il;
  if (usbpics_read(path, &img, &il)) return -1;
  int rc = icon_square(img, il, THUMB_SIZE, png, len);
  free(img);
  if (rc) return -1;
  mkdir(g_cache, 0777);
  char tmp[420];
  snprintf(tmp, sizeof(tmp), "%s.tmp", cpath);
  f = fopen(tmp, "wb");
  if (f) {
    int ok = fwrite(*png, 1, *len, f) == *len;
    if (fclose(f) == 0 && ok) {
      rename(tmp, cpath);
      static int added;
      if (++added % 100 == 0) prune_cache();
    }
    else unlink(tmp);
  }
  return 0;
}

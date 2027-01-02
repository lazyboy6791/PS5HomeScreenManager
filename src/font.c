#include "bigthread.h"
#include "font.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <pthread.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <time.h>
#include <unistd.h>

#include "fonts_data.h"
#include "log.h"
#include "samefile.h"
#include "platform.h"

/* the four files the home screen draws its text with */
static const char *const k_target[4] = {"SST-Light.otf", "SST-Roman.otf", "SST-Medium.otf", "SST-Bold.otf"};
#define N_TARGET 4

/* Sony fonts the console already has next to the SST ones; a family is offered when all its files are there.
 * files: what goes in place of SST-Light, SST-Roman, SST-Medium and SST-Bold */
#define CONSOLE_MAX_BYTES (16u * 1024 * 1024)
typedef struct {
  const char *key, *name, *note, *f[4];
} console_font_t;
static const console_font_t k_console[] = {
    {"sst_italic", "Sony System Font Italic", "Sony's italic variant of the console font", {"SST-LightItalic.otf", "SST-Italic.otf", "SST-MediumItalic.otf", "SST-BoldItalic.otf"}},
    {"sst_typewriter", "Sony System Font Typewriter", "Sony's typewriter style (two weights: regular and bold)", {"SSTTypewriter-Roman.otf", "SSTTypewriter-Roman.otf", "SSTTypewriter-Roman.otf", "SSTTypewriter-Bd.otf"}},
};
#define N_CONSOLE ((int)(sizeof(k_console) / sizeof(k_console[0])))

static char g_dir[300];     /* the console's font folder */
static char g_backup[300];  /* copies of the console's own four files */
static char g_custom[300];  /* the user's own fonts */
static char g_state[300];   /* which font is in place */
static char g_pending[300]; /* exists while the font has not been seen to work (the home screen has not restarted with it yet) */
static char g_fw[32];       /* the system software version now */
static char g_auto[300];    /* why the fonts were put back by themselves */

void font_init(const char *data_dir) {
  const char *d = getenv("HH_FONT_DIR");
  snprintf(g_dir, sizeof(g_dir), "%s", d && d[0] ? d : "/preinst/common/font");
  snprintf(g_backup, sizeof(g_backup), "%s/font_backup", data_dir);
  snprintf(g_custom, sizeof(g_custom), "%s/fonts", data_dir);
  snprintf(g_state, sizeof(g_state), "%s/font_state.txt", data_dir);
  snprintf(g_pending, sizeof(g_pending), "%s/font_pending", data_dir);
  snprintf(g_auto, sizeof(g_auto), "%s/font_autorestore.txt", data_dir);
}

static int mkdir_p(const char *p) {
  if (mkdir(p, 0777) == 0 || errno == EEXIST) return 0;
  char up[300];
  snprintf(up, sizeof(up), "%s", p);
  char *s = strrchr(up, '/');
  if (!s || s == up) return -1;
  *s = '\0';
  if (mkdir_p(up)) return -1;
  return mkdir(p, 0777) == 0 || errno == EEXIST ? 0 : -1;
}

static int read_all(const char *path, unsigned char **buf, size_t *len, size_t max) {
  struct stat st;
  if (stat(path, &st) || !S_ISREG(st.st_mode) || st.st_size <= 0 || (unsigned long long)st.st_size > max) return -1;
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

/* writes data to a temporary file next to path (tmp gets its name); nothing is changed at path yet */
static int stage_write(const char *path, const unsigned char *data, size_t len, char *tmp, size_t ts) {
  snprintf(tmp, ts, "%s.hsm_tmp", path);
  unlink(tmp);
  int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0777);
  if (fd < 0) return -1;
  size_t off = 0;
  while (off < len) {
    ssize_t w = write(fd, data + off, len - off);
    if (w <= 0) {
      close(fd);
      unlink(tmp);
      return -1;
    }
    off += (size_t)w;
  }
  fchmod(fd, 0777);
  fsync(fd);
  if (close(fd)) {
    unlink(tmp);
    return -1;
  }
  return 0;
}

/* writes to a temporary file next to path and renames it over path: a file the home screen has open keeps its old content,
 * and nobody ever sees half a file */
static int write_replace(const char *path, const unsigned char *data, size_t len) {
  if (file_same(path, data, len)) return 0;
  char tmp[400];
  if (stage_write(path, data, len, tmp, sizeof(tmp))) return -1;
  if (rename(tmp, path)) {
    unlink(tmp);
    return -1;
  }
  return 0;
}

static unsigned be16(const unsigned char *p) { return (unsigned)(p[0] << 8 | p[1]); }
static unsigned long be32(const unsigned char *p) { return ((unsigned long)p[0] << 24) | ((unsigned long)p[1] << 16) | ((unsigned long)p[2] << 8) | p[3]; }

int font_check(const unsigned char *d, size_t len, char *why, size_t ws) {
  if (len < 1024 || len > FONT_MAX_BYTES) {
    snprintf(why, ws, "A font file is between 1 KB and %u MB.", FONT_MAX_BYTES / (1024 * 1024));
    return -1;
  }
  int cff = !memcmp(d, "OTTO", 4);
  if (!cff && memcmp(d, "\x00\x01\x00\x00", 4) && memcmp(d, "true", 4)) {
    snprintf(why, ws, "That isn't a TrueType or OpenType font file (.ttf or .otf). Collections (.ttc) and web fonts (.woff) don't work.");
    return -1;
  }
  unsigned nt = be16(d + 4);
  if (nt < 4 || nt > 60 || 12 + (size_t)nt * 16 > len) {
    snprintf(why, ws, "The font file is damaged.");
    return -1;
  }
  int has_cmap = 0, has_head = 0, has_hhea = 0, has_hmtx = 0, has_maxp = 0, has_glyf = 0, has_loca = 0, has_cff = 0;
  for (unsigned i = 0; i < nt; i++) {
    const unsigned char *e = d + 12 + i * 16;
    unsigned long off = be32(e + 8), l = be32(e + 12);
    if (off > len || l > len || off + l > len) {
      snprintf(why, ws, "The font file is damaged (a part of it is missing).");
      return -1;
    }
    if (!memcmp(e, "cmap", 4)) has_cmap = 1;
    else if (!memcmp(e, "head", 4)) has_head = 1;
    else if (!memcmp(e, "hhea", 4)) has_hhea = 1;
    else if (!memcmp(e, "hmtx", 4)) has_hmtx = 1;
    else if (!memcmp(e, "maxp", 4)) has_maxp = 1;
    else if (!memcmp(e, "glyf", 4)) has_glyf = 1;
    else if (!memcmp(e, "loca", 4)) has_loca = 1;
    else if (!memcmp(e, "CFF ", 4) || !memcmp(e, "CFF2", 4)) has_cff = 1;
  }
  if (!(has_cmap && has_head && has_hhea && has_hmtx && has_maxp) || !((has_glyf && has_loca) || has_cff)) {
    snprintf(why, ws, "The font file is missing parts every font needs, so the console could not draw with it.");
    return -1;
  }
  (void)cff;
  return 0;
}

static int valid_custom_name(const char *n) {
  size_t l = strlen(n);
  if (l < 5 || l > 60 || n[0] == '.') return 0;
  for (size_t i = 0; i < l; i++)
    if (!isalnum((unsigned char)n[i]) && n[i] != '.' && n[i] != '-' && n[i] != '_' && n[i] != ' ' && n[i] != '(' && n[i] != ')') return 0;
  if (strstr(n, "..")) return 0;
  const char *dot = strrchr(n, '.');
  return dot && (!strcasecmp(dot, ".ttf") || !strcasecmp(dot, ".otf"));
}

static const console_font_t *console_find(const char *key) {
  for (int i = 0; i < N_CONSOLE; i++)
    if (!strcmp(k_console[i].key, key)) return &k_console[i];
  return NULL;
}

static int console_have(const console_font_t *c, long long *roman_size) {
  for (int i = 0; i < 4; i++) {
    char p[400];
    struct stat st;
    snprintf(p, sizeof(p), "%s/%s", g_dir, c->f[i]);
    if (stat(p, &st) || !S_ISREG(st.st_mode) || st.st_size < 1024 || (unsigned long long)st.st_size > CONSOLE_MAX_BYTES) return 0;
    if (i == 1 && roman_size) *roman_size = (long long)st.st_size;
  }
  return 1;
}

int font_load(const char *id, const unsigned char **buf, size_t *len, int *owned) {
  *owned = 0;
  if (!strncmp(id, "console:", 8)) {
    const console_font_t *c = console_find(id + 8);
    char p[400];
    unsigned char *b;
    if (!c || !console_have(c, NULL)) return -1;
    snprintf(p, sizeof(p), "%s/%s", g_dir, c->f[1]);
    if (read_all(p, &b, len, CONSOLE_MAX_BYTES)) return -1;
    *buf = b;
    *owned = 1;
    return 0;
  }
  if (!strncmp(id, "custom:", 7)) {
    if (!valid_custom_name(id + 7)) return -1;
    char p[400];
    snprintf(p, sizeof(p), "%s/%s", g_custom, id + 7);
    unsigned char *b;
    if (read_all(p, &b, len, FONT_MAX_BYTES)) return -1;
    *buf = b;
    *owned = 1;
    return 0;
  }
  for (int i = 0; i < FONT_BUILTIN_N; i++)
    if (!strcmp(FONT_BUILTIN[i].id, id)) {
      *buf = FONT_BUILTIN[i].data;
      *len = FONT_BUILTIN[i].len;
      return 0;
    }
  return -1;
}

void font_set_fw(const char *fw) { snprintf(g_fw, sizeof(g_fw), "%s", fw ? fw : ""); }

static int backup_ready(void) {
  char p[400];
  snprintf(p, sizeof(p), "%s/ok", g_backup);
  return access(p, F_OK) == 0;
}

static void current_id(char *out, size_t n) {
  out[0] = '\0';
  FILE *f = fopen(g_state, "r");
  if (!f) return;
  if (fgets(out, (int)n, f)) out[strcspn(out, "\r\n")] = '\0';
  fclose(f);
}

static void backup_fw(char *out, size_t n) {
  out[0] = '\0';
  char p[400];
  snprintf(p, sizeof(p), "%s/fw.txt", g_backup);
  FILE *f = fopen(p, "r");
  if (!f) return;
  if (fgets(out, (int)n, f)) out[strcspn(out, "\r\n")] = '\0';
  fclose(f);
}

/* the copies were made on another system software version than the one running now */
static int backup_from_other_fw(void) {
  char b[32];
  backup_fw(b, sizeof(b));
  return b[0] && g_fw[0] && strcmp(b, g_fw) != 0;
}

/* are the four files on the console still the font HSM put there? (an update puts the console's own back) */
static int files_are_ours(void) {
  char id[200];
  current_id(id, sizeof(id));
  if (!id[0]) return 0;
  const unsigned char *b;
  size_t l;
  int owned;
  if (font_load(id, &b, &l, &owned)) return 1; /* can't tell: leave things as they are */
  char p[400];
  unsigned char *c = NULL;
  size_t cl = 0;
  snprintf(p, sizeof(p), "%s/%s", g_dir, k_target[1]);
  int same = !read_all(p, &c, &cl, CONSOLE_MAX_BYTES) && cl == l && !memcmp(b, c, l);
  free(c);
  if (owned) free((void *)b);
  return same;
}

static int cmp_name(const void *a, const void *b) { return strcasecmp(*(char *const *)a, *(char *const *)b); }

void font_list_json(strbuf_t *sb) {
  char probe[400], cur[200];
  snprintf(probe, sizeof(probe), "%s/%s", g_dir, k_target[3]);
  current_id(cur, sizeof(cur));
  sb_puts(sb, "{\"ok\":true,\"available\":");
  sb_puts(sb, access(probe, F_OK) == 0 ? "true" : "false");
  sb_puts(sb, ",\"current\":");
  sb_json_str(sb, cur);
  sb_puts(sb, ",\"backup\":");
  sb_puts(sb, backup_ready() ? "true" : "false");
  char an[300];
  font_auto_note(an, sizeof(an));
  sb_puts(sb, ",\"auto_restored\":");
  sb_json_str(sb, an);
  sb_puts(sb, ",\"builtin\":[");
  for (int i = 0; i < FONT_BUILTIN_N; i++) {
    if (i) sb_puts(sb, ",");
    sb_puts(sb, "{\"id\":");
    sb_json_str(sb, FONT_BUILTIN[i].id);
    sb_puts(sb, ",\"name\":");
    sb_json_str(sb, FONT_BUILTIN[i].name);
    sb_puts(sb, ",\"license\":");
    sb_json_str(sb, FONT_BUILTIN[i].license);
    sb_printf(sb, ",\"size\":%zu}", FONT_BUILTIN[i].len);
  }
  sb_puts(sb, "],\"console\":[");
  int nc = 0;
  for (int i = 0; i < N_CONSOLE; i++) {
    long long rs = 0;
    if (!console_have(&k_console[i], &rs)) continue;
    if (nc++) sb_puts(sb, ",");
    char id[80];
    snprintf(id, sizeof(id), "console:%s", k_console[i].key);
    sb_puts(sb, "{\"id\":");
    sb_json_str(sb, id);
    sb_puts(sb, ",\"name\":");
    sb_json_str(sb, k_console[i].name);
    sb_puts(sb, ",\"license\":");
    sb_json_str(sb, k_console[i].note);
    sb_printf(sb, ",\"size\":%lld}", rs);
  }
  sb_puts(sb, "],\"custom\":[");
  char *names[FONT_MAX_CUSTOM];
  int n = 0;
  DIR *d = opendir(g_custom);
  struct dirent *e;
  while (d && (e = readdir(d)) && n < FONT_MAX_CUSTOM)
    if (valid_custom_name(e->d_name)) names[n++] = strdup(e->d_name);
  if (d) closedir(d);
  qsort(names, (size_t)n, sizeof(names[0]), cmp_name);
  for (int i = 0; i < n; i++) {
    char p[400];
    struct stat st;
    snprintf(p, sizeof(p), "%s/%s", g_custom, names[i]);
    if (i) sb_puts(sb, ",");
    sb_puts(sb, "{\"id\":");
    char id[100];
    snprintf(id, sizeof(id), "custom:%s", names[i]);
    sb_json_str(sb, id);
    sb_puts(sb, ",\"name\":");
    sb_json_str(sb, names[i]);
    sb_printf(sb, ",\"size\":%lld}", stat(p, &st) == 0 ? (long long)st.st_size : 0LL);
    free(names[i]);
  }
  sb_puts(sb, "]}");
}

int font_custom_add(const char *name, const unsigned char *data, size_t len, char *err, size_t es) {
  if (!valid_custom_name(name)) {
    snprintf(err, es, "The file name can only have letters, numbers, spaces and - _ . ( ) and must end in .ttf or .otf.");
    return -1;
  }
  if (font_check(data, len, err, es)) return -1;
  int count = 0;
  DIR *d = opendir(g_custom);
  struct dirent *e;
  while (d && (e = readdir(d)))
    if (valid_custom_name(e->d_name)) count++;
  if (d) closedir(d);
  if (count >= FONT_MAX_CUSTOM) {
    snprintf(err, es, "That is enough fonts of your own (%d). Remove one first.", FONT_MAX_CUSTOM);
    return -1;
  }
  if (mkdir_p(g_custom)) {
    snprintf(err, es, "Couldn't make the folder for your fonts.");
    return -1;
  }
  char p[400];
  snprintf(p, sizeof(p), "%s/%s", g_custom, name);
  if (write_replace(p, data, len)) {
    snprintf(err, es, "Couldn't save the font.");
    return -1;
  }
  hh_log("font: kept your font %s (%zu bytes)", name, len);
  return 0;
}

int font_custom_remove(const char *name, char *err, size_t es) {
  if (!valid_custom_name(name)) {
    snprintf(err, es, "That isn't one of your fonts.");
    return -1;
  }
  char p[400];
  snprintf(p, sizeof(p), "%s/%s", g_custom, name);
  if (unlink(p)) {
    snprintf(err, es, "That font is not there any more.");
    return -1;
  }
  hh_log("font: removed your font %s", name);
  return 0;
}

/* the console's own four files, copied once (and never over an earlier copy) */
static int backup_make(char *err, size_t es) {
  if (backup_ready()) return 0;
  if (mkdir_p(g_backup)) {
    snprintf(err, es, "Couldn't make the folder for the copies of the console's own fonts.");
    return -1;
  }
  for (int i = 0; i < N_TARGET; i++) {
    char src[400], dst[400];
    unsigned char *b;
    size_t l;
    snprintf(src, sizeof(src), "%s/%s", g_dir, k_target[i]);
    snprintf(dst, sizeof(dst), "%s/%s", g_backup, k_target[i]);
    if (read_all(src, &b, &l, FONT_MAX_BYTES)) {
      snprintf(err, es, "The console's own font %s can't be read, so nothing was changed.", k_target[i]);
      return -1;
    }
    int rc = write_replace(dst, b, l);
    unsigned char *c = NULL;
    size_t cl = 0;
    if (rc == 0 && (read_all(dst, &c, &cl, FONT_MAX_BYTES) || cl != l || memcmp(b, c, l))) rc = -1;
    free(c);
    free(b);
    if (rc) {
      snprintf(err, es, "Couldn't make a safe copy of the console's own font %s, so nothing was changed.", k_target[i]);
      return -1;
    }
  }
  char ok[400];
  snprintf(ok, sizeof(ok), "%s/ok", g_backup);
  FILE *f = fopen(ok, "w");
  if (!f) {
    snprintf(err, es, "Couldn't finish the copies of the console's own fonts, so nothing was changed.");
    return -1;
  }
  fputs("the console's own SST-Light, SST-Roman, SST-Medium and SST-Bold\n", f);
  fclose(f);
  char fp[400];
  snprintf(fp, sizeof(fp), "%s/fw.txt", g_backup);
  FILE *ff = fopen(fp, "w");
  if (ff) {
    fprintf(ff, "%s\n", g_fw);
    fclose(ff);
  }
  hh_log("font: the console's own %d font files were copied to %s", N_TARGET, g_backup);
  return 0;
}

static long long free_bytes(const char *dir) {
  struct statvfs sv;
  if (statvfs(dir, &sv)) return -1;
  return (long long)sv.f_bavail * (long long)sv.f_frsize;
}

/* Puts bs[i] in place of k_target[i]. All four are written to temporary files first; only when every one is complete are
 * they renamed over the console's files. A failure while writing changes nothing; a failure while renaming (very unlikely)
 * puts the ones already done back from the copies. */
static int put_files(const unsigned char *const *bs, const size_t *ls, char *err, size_t es) {
  char tmp[N_TARGET][400], dst[N_TARGET][400];
  int skip[N_TARGET] = {0}, nskip = 0;
  for (int i = 0; i < N_TARGET; i++) {
    snprintf(dst[i], sizeof(dst[i]), "%s/%s", g_dir, k_target[i]);
    tmp[i][0] = '\0';
    skip[i] = bs[i] && file_same(dst[i], bs[i], ls[i]); /* already holds exactly this font */
    nskip += skip[i];
  }
  if (nskip) hh_log("font: %d of the %d files already hold this font and are not written again", nskip, N_TARGET);
  for (int i = 0; i < N_TARGET; i++) {
    if (skip[i]) continue;
    if (!bs[i] || stage_write(dst[i], bs[i], ls[i], tmp[i], sizeof(tmp[i]))) {
      snprintf(err, es, "Couldn't write %s on the console (%s), so nothing was changed.", k_target[i], strerror(errno));
      for (int k = 0; k < i; k++)
        if (tmp[k][0]) unlink(tmp[k]);
      return -1;
    }
  }
  hh_log("font: all %d files were written completely; replacing the console's files now", N_TARGET - nskip);
  int done = 0;
  for (; done < N_TARGET; done++)
    if (!skip[done] && rename(tmp[done], dst[done])) break;
  if (done == N_TARGET) return 0;
  snprintf(err, es, "Couldn't replace %s on the console (%s); the earlier files were put back.", k_target[done], strerror(errno));
  for (int k = done; k < N_TARGET; k++)
    if (tmp[k][0]) unlink(tmp[k]);
  for (int i = 0; i < done; i++) {
    char s[400];
    unsigned char *b;
    size_t l;
    snprintf(s, sizeof(s), "%s/%s", g_backup, k_target[i]);
    if (!read_all(s, &b, &l, FONT_MAX_BYTES)) {
      write_replace(dst[i], b, l);
      free(b);
    }
  }
  return -1;
}

int font_apply(const char *id, char *err, size_t es) {
  unsigned char *own[N_TARGET] = {0};
  const unsigned char *bs[N_TARGET] = {0};
  size_t ls[N_TARGET] = {0};
  const unsigned char *one = NULL;
  size_t onel = 0;
  int one_owned = 0, rc = -1;
  char why[300], probe[400];
  if (!strncmp(id, "console:", 8)) {
    const console_font_t *c = console_find(id + 8);
    if (!c || !console_have(c, NULL)) {
      snprintf(err, es, "That font is not on this console.");
      return -1;
    }
    for (int i = 0; i < N_TARGET; i++) {
      int dup = -1;
      for (int k = 0; k < i; k++)
        if (!strcmp(c->f[k], c->f[i])) dup = k;
      if (dup >= 0) {
        bs[i] = bs[dup];
        ls[i] = ls[dup];
        continue;
      }
      snprintf(probe, sizeof(probe), "%s/%s", g_dir, c->f[i]);
      if (read_all(probe, &own[i], &ls[i], CONSOLE_MAX_BYTES)) {
        snprintf(err, es, "The console's font file %s can't be read, so nothing was changed.", c->f[i]);
        goto done;
      }
      bs[i] = own[i];
    }
  } else {
    if (font_load(id, &one, &onel, &one_owned)) {
      snprintf(err, es, "That font is not there any more.");
      return -1;
    }
    if (font_check(one, onel, why, sizeof(why))) {
      snprintf(err, es, "%s", why);
      goto done;
    }
    for (int i = 0; i < N_TARGET; i++) {
      bs[i] = one;
      ls[i] = onel;
    }
  }
  snprintf(probe, sizeof(probe), "%s/%s", g_dir, k_target[3]);
  if (access(probe, F_OK)) {
    snprintf(err, es, "This console has no system font folder, so the font can't be changed.");
    goto done;
  }
  if (backup_ready() && backup_from_other_fw() && !files_are_ours()) { /* an update put the console's own fonts back: they are the new originals */
    char okp[400];
    snprintf(okp, sizeof(okp), "%s/ok", g_backup);
    unlink(okp);
    unlink(g_state);
    hh_log("font: the system software changed since the copies were made and the console's own fonts are in place again: the copies are made anew");
  }
  if (backup_make(err, es)) goto done;
  long long fr = free_bytes(g_dir), need = 0, have = 0;
  for (int i = 0; i < N_TARGET; i++) {
    struct stat st;
    need += (long long)ls[i];
    snprintf(probe, sizeof(probe), "%s/%s", g_dir, k_target[i]);
    if (stat(probe, &st) == 0) have += st.st_size;
  }
  if (fr >= 0 && need - have + 256 * 1024 > fr) {
    snprintf(err, es, "This font is too big for the console's font drive (%lld KB free, %lld KB more needed). Choose a smaller font.", fr / 1024,
             (need - have + 256 * 1024 - fr + 1023) / 1024);
    goto done;
  }
  char rerr[300] = "";
  if (plat_remount(g_dir, 1, rerr, sizeof(rerr))) {
    snprintf(err, es, "The font drive could not be made writable (%s), so nothing was changed.", rerr);
    goto done;
  }
  hh_log("font: the font drive was made writable (%s)", rerr);
  rc = put_files(bs, ls, err, es);
  /* the drive is not put back to read-only: on the console that makes the next change fail until the console restarts */
  if (rc == 0) {
    FILE *f = fopen(g_state, "w");
    if (f) {
      fprintf(f, "%s\n", id);
      fclose(f);
    }
    unlink(g_auto);
    FILE *pf = fopen(g_pending, "w");
    if (pf) {
      fputs("the home screen has not restarted with this font yet\n", pf);
      fclose(pf);
    }
    hh_log("font: %s is now the system font (%lld bytes in all); it shows after the home screen restarts", id, need);
  } else hh_log("font: %s could not be put in place: %s", id, err);
done:
  for (int i = 0; i < N_TARGET; i++) free(own[i]);
  if (one_owned) free((void *)one);
  return rc;
}

typedef struct {
  unsigned char *b[N_TARGET];
  size_t l[N_TARGET];
} copies_t;

int font_changed(void) {
  char id[200];
  current_id(id, sizeof(id));
  return id[0] ? 1 : 0;
}

int font_restore(char *err, size_t es) {
  if (!backup_ready()) {
    snprintf(err, es, "The console's own fonts were never replaced, so there is nothing to put back.");
    return -1;
  }
  if (backup_from_other_fw() && !files_are_ours()) {
    char okp[400];
    snprintf(okp, sizeof(okp), "%s/ok", g_backup);
    unlink(okp);
    unlink(g_state);
    unlink(g_pending);
    hh_log("font: the system software changed since the copies were made and the console's own fonts are already back: nothing was put back, the old copies are not used");
    return 0;
  }
  copies_t c;
  memset(&c, 0, sizeof(c));
  int rc = -1;
  for (int i = 0; i < N_TARGET; i++) {
    char s[400];
    snprintf(s, sizeof(s), "%s/%s", g_backup, k_target[i]);
    if (read_all(s, &c.b[i], &c.l[i], FONT_MAX_BYTES)) {
      snprintf(err, es, "The copy of %s is missing, so the console's own font can't be put back from it.", k_target[i]);
      goto done;
    }
  }
  char rerr[300] = "";
  if (plat_remount(g_dir, 1, rerr, sizeof(rerr))) {
    snprintf(err, es, "The font drive could not be made writable (%s), so nothing was changed.", rerr);
    goto done;
  }
  hh_log("font: the font drive was made writable (%s)", rerr);
  rc = put_files((const unsigned char *const *)c.b, c.l, err, es);
  if (rc == 0) {
    unlink(g_state);
    unlink(g_pending);
    hh_log("font: the console's own fonts are back; they show after the home screen restarts");
  } else hh_log("font: the console's own fonts could not be put back: %s", err);
done:
  for (int i = 0; i < N_TARGET; i++) free(c.b[i]);
  return rc;
}

/* ---- the watch after a restart ---------------------------------------------------------------------------------- */

void font_auto_note(char *out, size_t n) {
  out[0] = '\0';
  FILE *f = fopen(g_auto, "r");
  if (!f) return;
  if (fgets(out, (int)n, f)) out[strcspn(out, "\r\n")] = '\0';
  fclose(f);
}

static long long now_ms(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static volatile int g_watching;

static void *watch_worker(void *arg) {
  int last = (int)(intptr_t)arg;
  const char *dv = getenv("HH_FONT_WATCH_DIV"); /* tests: shorter times */
  int div = dv ? atoi(dv) : 1;
  if (div < 1) div = 1;
  long long window = 30000 / div, gone_max = 15000 / div, poll = 250 / div;
  if (poll < 5) poll = 5;
  long long t0 = now_ms(), gone_at = 0;
  int restarts = 0, bad = 0;
  char why[300] = "";
  while (now_ms() - t0 < window) {
    int pid = plat_shellui_pid();
    long long t = now_ms();
    if (pid == 0) {
      if (!gone_at) gone_at = t;
      if (t - gone_at >= gone_max) {
        bad = 1;
        snprintf(why, sizeof(why), "The home screen did not come back after the font change, so the console's own fonts were put back.");
        break;
      }
    } else if (pid > 0) {
      gone_at = 0;
      if (pid != last) {
        last = pid;
        if (++restarts >= 3) {
          bad = 1;
          snprintf(why, sizeof(why), "The home screen kept restarting after the font change, so the console's own fonts were put back.");
          break;
        }
      }
    }
    struct timespec ts = {0, (long)(poll * 1000000)};
    nanosleep(&ts, NULL);
  }
  if (bad) {
    hh_log("font: watch: %s (home screen started %d time%s)", why, restarts, restarts == 1 ? "" : "s");
    char err[300] = "";
    if (font_restore(err, sizeof(err)) == 0) {
      FILE *f = fopen(g_auto, "w");
      if (f) {
        fprintf(f, "%s\n", why);
        fclose(f);
      }
    } else {
      hh_log("font: watch: the console's own fonts could not be put back: %s", err);
      FILE *f = fopen(g_auto, "w");
      if (f) {
        fprintf(f, "%s But putting them back did not work (%s): use Use the original font.\n", why, err);
        fclose(f);
      }
    }
  } else if (restarts > 0) {
    unlink(g_pending);
    hh_log("font: watch: the home screen has been steady for %lld seconds with the new font (started %d time%s)", window / 1000 > 0 ? window / 1000 : 0LL, restarts, restarts == 1 ? "" : "s");
  } else hh_log("font: watch: the home screen did not restart in the watch time, the font is still not confirmed");
  g_watching = 0;
  return NULL;
}

int font_change_pending(void) { return access(g_pending, F_OK) == 0; }

void font_shell_restarted(int old_pid) {
  if (access(g_pending, F_OK) != 0 || g_watching) return;
  g_watching = 1;
  pthread_t t;
  if (hh_thread(&t, watch_worker, (void *)(intptr_t)old_pid, HH_STACK_BIG) != 0) {
    g_watching = 0;
    return;
  }
  pthread_detach(t);
  hh_log("font: watching the home screen for 30 seconds after the restart (3 starts, or gone for 15 seconds, puts the console's own fonts back)");
}

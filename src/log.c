#include "log.h"

#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define LOG_MAX (1024 * 1024)

static char g_path[300];
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;

void hh_log_init(const char *path) {
  snprintf(g_path, sizeof(g_path), "%s", path);
}

void hh_log(const char *fmt, ...) {
  if (!g_path[0]) return;
  pthread_mutex_lock(&g_mx);
  struct stat st;
  if (stat(g_path, &st) == 0 && st.st_size > LOG_MAX) {
    char old[320];
    snprintf(old, sizeof(old), "%s.old", g_path);
    rename(g_path, old);
  }
  FILE *f = fopen(g_path, "a");
  if (f) {
    time_t now = time(NULL);
    struct tm tm;
    char ts[32] = "";
    if (localtime_r(&now, &tm)) strftime(ts, sizeof(ts), "%m-%d %H:%M:%S", &tm);
    fprintf(f, "%s ", ts);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
  }
  pthread_mutex_unlock(&g_mx);
}

/* Appends the last max_bytes of a file, starting at a full line. Returns how many bytes of the file exist. */
static long append_tail(const char *path, strbuf_t *sb, size_t max_bytes) {
  FILE *f = fopen(path, "rb");
  if (!f) return 0;
  fseek(f, 0, SEEK_END);
  long size = ftell(f);
  long from = size > (long)max_bytes ? size - (long)max_bytes : 0;
  fseek(f, from, SEEK_SET);
  char *buf = malloc((size_t)(size - from) + 1);
  if (buf) {
    size_t n = fread(buf, 1, (size_t)(size - from), f);
    buf[n] = '\0';
    char *start = buf;
    if (from > 0) { /* start at a full line */
      char *nl = strchr(buf, '\n');
      if (nl) start = nl + 1;
    }
    hh_log_mask(start); /* older lines: no profile names or full account IDs */
    sb_puts(sb, start);
    free(buf);
  }
  fclose(f);
  return size;
}

void hh_account_str(char *out, size_t n, const unsigned char id[8]) {
  int any = 0;
  for (int i = 0; i < 8; i++) any |= id[i];
  if (!any) snprintf(out, n, "no account ID");
  else snprintf(out, n, "account ...%02x%02x", id[6], id[7]);
}

static int is_hex(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
static void cut(char *from, size_t len) { memmove(from, from + len, strlen(from + len) + 1); }

/* one line, without its '\n' (the caller ends it with '\0'); returns 1 when something was changed */
static int mask_line(char *s) {
  int changed = 0;
  char *p;
  /* "account: NAME (slot N)" -> "account: slot N" (the lines of offline activation and the fake sign-in) */
  if ((p = strstr(s, "account: ")) != NULL) {
    char *a = p + 9, *sl = strstr(a, " (slot ");
    if (sl && sl > a) {
      char *d = sl + 7;
      while (*d >= '0' && *d <= '9') d++;
      if (d > sl + 7 && *d == ')') {
        cut(d, 1);                     /* the ")" */
        cut(a, (size_t)(sl + 2 - a));  /* "NAME (" */
        changed = 1;
      }
    }
  }
  /* "account: USER (NAME) can't be read" -> "account: USER can't be read" */
  if ((p = strstr(s, "account: ")) != NULL) {
    char *a = p + 9, *sp = strchr(a, ' '), *e = strstr(a, ") can't be read");
    if (sp && e && sp[1] == '(' && sp < e) {
      cut(sp, (size_t)(e + 1 - sp));
      changed = 1;
    }
  }
  /* "slot N NAME: account" -> "slot N: account" (the account look at start-up) */
  for (p = s; (p = strstr(p, "slot ")) != NULL;) {
    char *d = p + 5;
    while (*d >= '0' && *d <= '9') d++;
    char *acc = d > p + 5 && *d == ' ' ? strstr(d, ": account ") : NULL;
    char *semi = strchr(d, ';');
    if (!acc) acc = d > p + 5 && *d == ' ' ? strstr(d, ": no account ID") : NULL;
    if (acc && (!semi || acc < semi)) {
      cut(d, (size_t)(acc - d));
      changed = 1;
    }
    p = d;
  }
  /* "account " and 16 hex digits -> "account ...a1b2" or "no account ID" */
  for (p = s; (p = strstr(p, "account ")) != NULL;) {
    char *h = p + 8;
    int k = 0, zero = 1;
    while (k < 16 && is_hex(h[k])) zero &= h[k] == '0', k++;
    if (k == 16 && !is_hex(h[16])) {
      char rep[24];
      if (zero) snprintf(rep, sizeof(rep), "no account ID");
      else snprintf(rep, sizeof(rep), "account ...%c%c%c%c", h[12], h[13], h[14], h[15]);
      size_t rl = strlen(rep);
      memcpy(p, rep, rl);
      cut(p + rl, (size_t)(h + 16 - (p + rl)));
      changed = 1;
      p += rl;
    } else p = h;
  }
  return changed;
}

static int mask_text(char *s) {
  int n = 0;
  char *line = s;
  while (*line) {
    char *nl = strchr(line, '\n');
    if (nl) *nl = '\0';
    n += mask_line(line);
    size_t l = strlen(line);
    if (!nl) break;
    line[l] = '\n';
    if (line + l != nl) cut(line + l + 1, (size_t)(nl - (line + l))); /* the line got shorter: close the gap */
    line += l + 1;
  }
  return n;
}

void hh_log_mask(char *s) { mask_text(s); }

static int clean_file(const char *path) {
  FILE *f = fopen(path, "rb");
  if (!f) return 0;
  fseek(f, 0, SEEK_END);
  long size = ftell(f);
  fseek(f, 0, SEEK_SET);
  char *buf = size > 0 ? malloc((size_t)size + 1) : NULL;
  size_t got = buf ? fread(buf, 1, (size_t)size, f) : 0;
  fclose(f);
  if (!buf) return 0;
  buf[got] = '\0';
  int n = (got == (size_t)size && strlen(buf) == got) ? mask_text(buf) : 0; /* a file with a 0 byte in it is left alone */
  if (n) {
    char tmp[340];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *o = fopen(tmp, "wb");
    size_t len = strlen(buf);
    if (o && fwrite(buf, 1, len, o) == len && fclose(o) == 0) {
      if (rename(tmp, path) != 0) { unlink(tmp); n = 0; }
    } else {
      if (o) fclose(o);
      unlink(tmp);
      n = 0;
    }
  }
  free(buf);
  return n;
}

int hh_log_clean_files(void) {
  if (!g_path[0]) return 0;
  pthread_mutex_lock(&g_mx);
  char old[320];
  snprintf(old, sizeof(old), "%s.old", g_path);
  int n = clean_file(g_path) + clean_file(old);
  pthread_mutex_unlock(&g_mx);
  return n;
}

/* The log is moved to <log>.old when it gets big, so right after that the log file holds only the last few
 * lines. The newest part of the old file goes first so the answer still has max_bytes of history. */
void hh_log_tail(strbuf_t *sb, size_t max_bytes) {
  pthread_mutex_lock(&g_mx);
  struct stat st;
  if (!g_path[0] || stat(g_path, &st) != 0) {
    pthread_mutex_unlock(&g_mx);
    sb_puts(sb, "(empty)\n");
    return;
  }
  size_t have = (size_t)st.st_size > max_bytes ? max_bytes : (size_t)st.st_size;
  if (have < max_bytes) {
    char old[320];
    snprintf(old, sizeof(old), "%s.old", g_path);
    append_tail(old, sb, max_bytes - have);
  }
  append_tail(g_path, sb, max_bytes);
  pthread_mutex_unlock(&g_mx);
}

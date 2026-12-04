/* A file that already holds exactly these bytes is not written again: less wear on the console's drive and no time lost
 * when the same thing is applied twice. */
#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static inline int file_same(const char *path, const void *data, size_t len) {
  struct stat st;
  if (stat(path, &st) != 0 || !S_ISREG(st.st_mode) || (unsigned long long)st.st_size != (unsigned long long)len) return 0;
  FILE *f = fopen(path, "rb");
  if (!f) return 0;
  const unsigned char *d = data;
  unsigned char buf[16384];
  size_t off = 0;
  int same = 1;
  while (off < len && same) {
    size_t want = len - off < sizeof(buf) ? len - off : sizeof(buf);
    if (fread(buf, 1, want, f) != want || memcmp(buf, d + off, want) != 0) same = 0;
    off += want;
  }
  fclose(f);
  return same;
}

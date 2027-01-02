#include "bigthread.h"
#include "folders.h"
#include "sysredirect.h"
#include <sys/time.h>

#include <ctype.h>
#include <pthread.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "custom.h"
#include "icons.h"
#include "texture.h"
#include "log.h"
#include "platform.h"

#include <time.h>

/* Adding a tile needs the console's installer, which can take about 90 seconds
 * on newer firmware. While a folder is being saved the background check must
 * not "repair" its tile (it isn't in the console's database yet, so the check
 * would start a second install of the same tile). */
static volatile int g_busy;


void folders_hold(int on) {
  if (on) __sync_fetch_and_add(&g_busy, 1);
  else __sync_fetch_and_sub(&g_busy, 1);
}

int folders_busy(void) { return g_busy > 0; }

/* The repair limit: a folder tile two repairs in a row didn't register is not repaired again until HSM starts again,
 * so a console that doesn't take it can't be put through an install (and a home screen restart) over and over. */
static struct { char id[16]; int fails; } g_rep[FOLDER_MAX];
static int g_nrep;
int folders_gave_up(const char *tid) {
  for (int i = 0; i < g_nrep; i++)
    if (!strcmp(g_rep[i].id, tid)) return g_rep[i].fails >= 2;
  return 0;
}
static void repair_failed(const char *tid) {
  int i = 0;
  while (i < g_nrep && strcmp(g_rep[i].id, tid)) i++;
  if (i == g_nrep) {
    if (g_nrep >= FOLDER_MAX) return;
    snprintf(g_rep[g_nrep].id, sizeof(g_rep[0].id), "%s", tid);
    g_rep[g_nrep++].fails = 0;
  }
  if (++g_rep[i].fails == 2)
    hh_log("folder repair: %s still isn't registered after 2 repairs; it isn't repaired again until Home Screen Manager starts again", tid);
}

static char g_swept_ids[16][16];
static int g_nswept, g_sweep_ran;
int folders_sweep_ran(void) { return __atomic_load_n(&g_sweep_ran, __ATOMIC_ACQUIRE); }
int folders_swept_ids(char (*out)[16], int max) {
  int n = __atomic_load_n(&g_nswept, __ATOMIC_ACQUIRE);
  if (n > max) n = max;
  for (int i = 0; i < n; i++) memcpy(out[i], g_swept_ids[i], 16);
  return n;
}

static long now_ms(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (long)(t.tv_sec * 1000L + t.tv_nsec / 1000000L);
}

static struct {
  char data_dir[256];
  char app_dir[256];
  char app_db[300];
  int port;
} F;


void folders_set_db_path(const char *path) { snprintf(F.app_db, sizeof(F.app_db), "%s", path ? path : ""); }

#define GAMES_FULL 0x8A /* typical dispLocation of a Games tab tile */
#define MEDIA_FULL 0xBC /* typical dispLocation of a Media tab tile */

/* ------------------------------------------------------------------------- */
/* helpers                                                                   */
/* ------------------------------------------------------------------------- */

static void ferr(hh_t *h, const char *fmt, const char *a) {
  snprintf(h->err, sizeof(h->err), fmt, a ? a : "");
}

static sqlite3_stmt *prep(hh_t *h, const char *sql) {
  sqlite3_stmt *st = NULL;
  if (sqlite3_prepare_v2(h->db, sql, -1, &st, NULL) != SQLITE_OK) {
    ferr(h, "Database error: %s", sqlite3_errmsg(h->db));
    return NULL;
  }
  return st;
}

static int run1(hh_t *h, const char *sql, const char *a, const char *b) {
  sqlite3_stmt *st = prep(h, sql);
  if (!st) return -1;
  if (a) sqlite3_bind_text(st, 1, a, -1, SQLITE_TRANSIENT);
  if (b) sqlite3_bind_text(st, 2, b, -1, SQLITE_TRANSIENT);
  int rc = sqlite3_step(st);
  sqlite3_finalize(st);
  if (rc != SQLITE_DONE && rc != SQLITE_ROW) {
    ferr(h, "Database error: %s", sqlite3_errmsg(h->db));
    return -1;
  }
  return 0;
}

static long long count1(hh_t *h, const char *sql, const char *a) {
  sqlite3_stmt *st = prep(h, sql);
  long long n = 0;
  if (!st) return 0;
  if (a) sqlite3_bind_text(st, 1, a, -1, SQLITE_TRANSIENT);
  if (sqlite3_step(st) == SQLITE_ROW) n = sqlite3_column_int64(st, 0);
  sqlite3_finalize(st);
  return n;
}

/* 1 if the game is in that folder. */
static int is_member(hh_t *h, const char *tid, const char *folder) {
  sqlite3_stmt *st = prep(h, "SELECT count(*) FROM hh.folder_items WHERE title_id=?1 AND folder=?2");
  int n = 0;
  if (!st) return 0;
  sqlite3_bind_text(st, 1, tid, -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(st, 2, folder, -1, SQLITE_TRANSIENT);
  if (sqlite3_step(st) == SQLITE_ROW) n = sqlite3_column_int(st, 0) > 0;
  sqlite3_finalize(st);
  return n;
}

static int col_exists(hh_t *h, const char *table, const char *col) {
  sqlite3_stmt *st = prep(h, "SELECT count(*) FROM pragma_table_info(?1, 'main') WHERE name=?2");
  int n = 0;
  if (!st) return 0;
  sqlite3_bind_text(st, 1, table, -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(st, 2, col, -1, SQLITE_TRANSIENT);
  if (sqlite3_step(st) == SQLITE_ROW) n = sqlite3_column_int(st, 0);
  sqlite3_finalize(st);
  return n > 0;
}

int folders_is_folder(const char *tid) {
  return tid && strncmp(tid, FOLDER_PREFIX, 4) == 0 && hh_valid_tid(tid);
}

static int write_file(const char *path, const void *data, size_t len) {
  char tmp[600];
  snprintf(tmp, sizeof(tmp), "%s.tmp", path);
  FILE *f = fopen(tmp, "wb");
  if (!f) return -1;
  int ok = fwrite(data, 1, len, f) == len;
  ok = (fclose(f) == 0) && ok;
  if (!ok || rename(tmp, path)) {
    unlink(tmp);
    return -1;
  }
  chmod(path, 0777);
  return 0;
}

static int read_file(const char *path, unsigned char **out, size_t *len) {
  struct stat st;
  if (stat(path, &st) || st.st_size <= 0 || st.st_size > 16 * 1024 * 1024) return -1;
  FILE *f = fopen(path, "rb");
  if (!f) return -1;
  *out = malloc((size_t)st.st_size);
  if (!*out) {
    fclose(f);
    return -1;
  }
  *len = fread(*out, 1, (size_t)st.st_size, f);
  fclose(f);
  if (*len != (size_t)st.st_size) {
    free(*out);
    return -1;
  }
  return 0;
}

static void mkdirs(const char *path) {
  char tmp[512];
  snprintf(tmp, sizeof(tmp), "%s", path);
  for (char *p = tmp + 1; *p; p++) {
    if (*p == '/') {
      *p = '\0';
      mkdir(tmp, 0777);
      *p = '/';
    }
  }
  mkdir(tmp, 0777);
}

void folders_init(const folders_cfg_t *cfg) {
  snprintf(F.data_dir, sizeof(F.data_dir), "%s", cfg->data_dir);
  snprintf(F.app_dir, sizeof(F.app_dir), "%s", cfg->app_dir);
  F.port = cfg->port;
}

static void custom_icon_path(const char *tid, char *out, size_t n) {
  snprintf(out, n, "%s/folders/%s.png", F.data_dir, tid);
}

/* the background as the tile uses it (BC7 DDS) and the picture (JPEG) */
static void bg_dds_path(const char *tid, char *out, size_t n) {
  snprintf(out, n, "%s/folders/%s_pic0.dds", F.data_dir, tid);
}

static void bg_jpg_path(const char *tid, char *out, size_t n) {
  snprintf(out, n, "%s/folders/%s_bg.jpg", F.data_dir, tid);
}

int folders_bg_path(const char *tid, char *out, size_t outsz) {
  if (!folders_is_folder(tid)) return -1;
  bg_jpg_path(tid, out, outsz);
  struct stat st;
  return stat(out, &st) == 0 ? 0 : -1;
}

int folders_icon_path(const char *tid, char *out, size_t outsz) {
  if (!folders_is_folder(tid)) return -1;
  snprintf(out, outsz, "%s/%s/sce_sys/icon0.png", F.app_dir, tid);
  struct stat st;
  return stat(out, &st) == 0 ? 0 : -1;
}

/* Name + recency of a title as the home screen shows it. */
static void title_info(hh_t *h, const char *tid, char *name, size_t namesz, long long *recent) {
  name[0] = '\0';
  *recent = 0;
  char sql[600];
  for (int i = 0; i < h->nusers && !name[0]; i++) {
    char icon_t[96], con_t[96];
    snprintf(icon_t, sizeof(icon_t), "tbl_iconinfo_%s", h->users[i]);
    snprintf(con_t, sizeof(con_t), "tbl_concepticoninfo_%s", h->users[i]);
    int has_con = col_exists(h, con_t, "conceptName") && col_exists(h, icon_t, "localConceptId");
    int has_name = col_exists(h, icon_t, "titleName");
    int has_acc = col_exists(h, icon_t, "lastAccessIndex");
    snprintf(sql, sizeof(sql),
             "SELECT %s, %s FROM main.\"%s\" i %s%s%s WHERE i.titleId=?1 LIMIT 1",
             has_con ? (has_name ? "coalesce(nullif(c.conceptName,''), i.titleName)" : "c.conceptName")
                     : (has_name ? "i.titleName" : "NULL"),
             has_acc ? "i.lastAccessIndex" : "0", icon_t,
             has_con ? "LEFT JOIN main.\"" : "", has_con ? con_t : "",
             has_con ? "\" c ON c.localConceptId = i.localConceptId" : "");
    sqlite3_stmt *st = prep(h, sql);
    if (!st) continue;
    sqlite3_bind_text(st, 1, tid, -1, SQLITE_TRANSIENT);
    if (sqlite3_step(st) == SQLITE_ROW) {
      const char *n = (const char *)sqlite3_column_text(st, 0);
      if (n) snprintf(name, namesz, "%s", n);
      *recent = sqlite3_column_int64(st, 1);
    }
    sqlite3_finalize(st);
  }
  if (!name[0]) snprintf(name, namesz, "%s", tid);
}

/* The console's uninstall answers 0 for a tile it doesn't know, yet its rows stay in the home screen database,
 * and the next install-all by another tool (ps4mount) shows the tile again. So the rows of one of OUR folder
 * tiles are taken out here too. Tables that don't exist are skipped quietly. */
static int table_exists(hh_t *h, const char *name) {
  return count1(h, "SELECT count(*) FROM main.sqlite_master WHERE type='table' AND name=?1", name) > 0;
}

static int purge_tile_rows(hh_t *h, const char *tid) { /* how many deletes failed (the error is in h->err) */
  if (!folders_is_folder(tid)) return 0;
  char sql[240], cid[64], t[80];
  int bad = 0;
  snprintf(cid, sizeof(cid), "cid:local:%s", tid);
  for (int i = 0; i < h->nusers; i++) {
    snprintf(t, sizeof(t), "tbl_iconinfo_%s", h->users[i]);
    if (table_exists(h, t)) {
      snprintf(sql, sizeof(sql), "DELETE FROM main.\"%s\" WHERE titleId=?1", t);
      bad += run1(h, sql, tid, NULL) != 0;
    }
    snprintf(t, sizeof(t), "tbl_concepticoninfo_%s", h->users[i]);
    if (table_exists(h, t)) {
      snprintf(sql, sizeof(sql), "DELETE FROM main.\"%s\" WHERE localConceptId=?1", t);
      bad += run1(h, sql, cid, NULL) != 0;
    }
  }
  if (table_exists(h, "tbl_conceptmetadata")) bad += run1(h, "DELETE FROM main.tbl_conceptmetadata WHERE localConceptId=?1", cid, NULL) != 0;
  if (table_exists(h, "tbl_contentinfo")) bad += run1(h, "DELETE FROM main.tbl_contentinfo WHERE titleId=?1", tid, NULL) != 0;
  sysredirect_appinfo_forget(tid); /* and out of appinfo.db, so the console can't bring it back from there */
  return bad;
}

static int tile_present(hh_t *h, const char *tid) {
  char sql[200];
  for (int i = 0; i < h->nusers; i++) {
    snprintf(sql, sizeof(sql), "SELECT count(*) FROM main.\"tbl_iconinfo_%s\" WHERE titleId=?1",
             h->users[i]);
    if (count1(h, sql, tid) > 0) return 1;
  }
  return 0;
}

/* 1 if the tile table can be read and holds tiles. A busy or half-written database answers with nothing,
 * which must not be taken for "all folder tiles are gone". */
static int db_answers(hh_t *h) {
  char sql[200];
  for (int i = 0; i < h->nusers; i++) {
    snprintf(sql, sizeof(sql), "SELECT count(*) FROM main.\"tbl_iconinfo_%s\"", h->users[i]);
    sqlite3_stmt *st = prep(h, sql);
    if (!st) return 0;
    int ok = sqlite3_step(st) == SQLITE_ROW && sqlite3_column_int64(st, 0) > 0;
    sqlite3_finalize(st);
    if (ok) return 1;
  }
  return 0;
}

/* Puts the folder tile on the chosen tab and makes it visible.
 * Returns 1 if something had to change. */
static int place_tile(hh_t *h, const char *tid, const char *tab) {
  int games = strcmp(tab, "media") != 0;
  int set = games ? HH_BIT_GAMES : HH_BIT_MEDIA, clr = games ? HH_BIT_MEDIA : HH_BIT_GAMES;
  int full = games ? GAMES_FULL : MEDIA_FULL;
  char sql[400], expr[200];
  snprintf(expr, sizeof(expr),
           "CASE WHEN (dispLocation & ~6) = 0 THEN %d ELSE ((dispLocation | %d) & ~%d) END",
           full, set, clr);
  int changed = 0;
  for (int i = 0; i < h->nusers; i++) {
    const char *u = h->users[i];
    snprintf(sql, sizeof(sql),
             "SELECT count(*) FROM main.\"tbl_iconinfo_%s\" WHERE titleId=?1 AND "
             "(visible = 0%s)",
             u, h->has_disp[i] ? games ? " OR (dispLocation & 2) = 0 OR (dispLocation & 4) != 0"
                                       : " OR (dispLocation & 4) = 0 OR (dispLocation & 2) != 0"
                               : "");
    if (count1(h, sql, tid) == 0) continue;
    changed = 1;
    if (h->has_disp[i])
      snprintf(sql, sizeof(sql),
               "UPDATE main.\"tbl_iconinfo_%s\" SET visible=1, dispLocation=%s WHERE titleId=?1", u, expr);
    else
      snprintf(sql, sizeof(sql), "UPDATE main.\"tbl_iconinfo_%s\" SET visible=1 WHERE titleId=?1", u);
    run1(h, sql, tid, NULL);
  }
  if (changed && col_exists(h, "tbl_contentinfo", "dispLocation")) {
    snprintf(sql, sizeof(sql), "UPDATE main.tbl_contentinfo SET dispLocation=%s WHERE titleId=?1", expr);
    run1(h, sql, tid, NULL);
  }
  return changed;
}

/* ------------------------------------------------------------------------- */
/* tile files                                                                */
/* ------------------------------------------------------------------------- */

/* param.json: a launcher whose "game" is our folder page. The category decides the tab the console puts a new tile in
 * when it installs it (tested on the console): 0 is the Games tab, 65536 the Media tab. So a folder of the Media tab gets
 * 65536 and every other one 0, and the tile never starts in the wrong tab. */
static void folder_tab(hh_t *h, const char *tid, char *tab, size_t n);
static int tile_category(hh_t *h, const char *tid) {
  char tab[16];
  folder_tab(h, tid, tab, sizeof(tab));
  return strcmp(tab, "media") == 0 ? 65536 : 0;
}

/* A new folder tile's param.json: every field, with Breeze 1.9's values (attribute 1644167168, attribute3 1048576, badge 1,
 * gameIntent); of the five ways tried, this one was kept (Games tab, no buttons, no moving). A folder of the Games tab is
 * written with the Media Gallery's category (67108864): the tile stays in the Games tab and has no buttons, the folder can
 * still be entered. A folder of the Media tab keeps 65536 (and has its Start button). */
/* The way a folder tile is handed to the console: 0 to 5, the tile file (way % 3) and the install (way / 3).
 * Tile files: 0 today's (Breeze 1.9 fields, the Media Gallery's category for a Games tab folder), 1 the same with
 * category 0 (as before 2.4), 2 the Media Gallery test tile (its category, attributes 0, no game launch entry).
 * Install: 0 with HSM's cover over the apps folder, 1 without it. 0 is the normal way. On a console that doesn't
 * register a folder tile that way, HSM tries the others once and keeps the one that works (install_way.txt in the
 * data folder). Nobody knows which firmware handles which way, so it is found out on the console itself. */
static int g_way = -1;
static int way_now(void) {
  if (g_way < 0) {
    char p[600];
    snprintf(p, sizeof(p), "%s/install_way.txt", F.data_dir);
    FILE *f = fopen(p, "r");
    g_way = 0;
    if (f) {
      if (fscanf(f, "%d", &g_way) != 1 || g_way < 0 || g_way > 5) g_way = 0;
      fclose(f);
    }
  }
  return g_way;
}
static const char *way_name(int w) {
  static const char *n[6] = {"the normal way", "with category 0", "as the Media Gallery test tile", "without the cover",
                             "with category 0, without the cover", "as the Media Gallery test tile, without the cover"};
  return w >= 0 && w < 6 ? n[w] : n[0];
}
static int way_tile(void) { return way_now() % 3; }
static int way_nocover(int w) { return w / 3; }
static int param_cat(hh_t *h, const char *tid) {
  if (tile_category(h, tid) != 0) return 65536;
  return way_tile() == 1 ? 0 : 67108864;
}

static int write_param(hh_t *h, const char *tid, const char *name, const char *path) {
  strbuf_t pj;
  sb_init(&pj);
  int cat = param_cat(h, tid);
  sb_printf(&pj, "{\n");
  sb_puts(&pj, "  \"ageLevel\": {\n    \"default\": 0\n  },\n");
  sb_printf(&pj, "  \"applicationCategoryType\": %d,\n", cat);
  sb_puts(&pj, "  \"applicationDrmType\": \"free\",\n");
  int mg = cat == 67108864 && way_tile() == 2; /* the Media Gallery test tile */
  sb_printf(&pj, "  \"attribute\": %ld,\n  \"attribute2\": 0,\n  \"attribute3\": %ld,\n", mg ? 0L : 1644167168L, mg ? 0L : 1048576L);
  sb_printf(&pj, "  \"conceptId\": \"%s\",\n", tid + 4);
  sb_printf(&pj, "  \"contentBadgeType\": %d,\n", 1);
  sb_printf(&pj, "  \"contentId\": \"UP9000-%s_00-HSMFOLDER0000001\",\n  \"contentVersion\": \"01.000.000\",\n  \"downloadDataSize\": %d,\n", tid, 256);
  if (!mg) sb_puts(&pj, "  \"gameIntent\": {\n    \"permittedIntents\": [\n      {\n        \"intentType\": \"launchActivity\"\n      }\n    ]\n  },\n");
  /* test: the media hub link in the tile's own file, so the console creates a Games tab folder with its name and Start
   * button (the link it has in app.db is hubAppUri, in appinfo.db HUBAPP_URI; which name param.json uses is not known) */
  if (cat == 67108864) {
    sb_printf(&pj, "  \"hubAppUri\": \"psmediahub:main?titleId=%s\",\n", tid);
    sb_printf(&pj, "  \"hubappUri\": \"psmediahub:main?titleId=%s\",\n", tid);
  }
  sb_printf(&pj, "  \"deeplinkUri\": \"http://127.0.0.1:%d/folder/%s\",\n"
                 "  \"localizedParameters\": {\n    \"defaultLanguage\": \"en-US\",\n"
                 "    \"en-US\": {\n      \"titleName\": ", F.port, tid);
  sb_json_str(&pj, name);
  sb_puts(&pj, "\n    }\n  }");
  sb_puts(&pj, ",\n  \"masterVersion\": \"01.00\",\n  \"requiredSystemSoftwareVersion\": \"0x0000000000000000\",\n  \"sdkVersion\": \"0x0000000000000000\",\n  \"versionFileUri\": \"\"");
  sb_printf(&pj, ",\n  \"titleId\": \"%s\"\n}\n", tid);
  int rc = pj.oom ? -1 : write_file(path, pj.data, pj.len);
  sb_free(&pj);
  if (rc) {
    ferr(h, "Couldn't write %.400s.", path);
    return -1;
  }
  return 0;
}

/* ---- the folder cover (the automatic picture) ----
 * The games drawn on it are kept in hh.folder_cover.cover. With "Show random games on the folder cover" on (random=1),
 * they are picked at random from the folder; hh.folder_cover.used holds the games already shown in this round, so every
 * game of the folder is shown before any comes again. A game that is no longer installed (no tile row for any user) is
 * never drawn, and a cover that shows one is drawn again. */
#define COVER_MAX_ITEMS 512

static int cover_read(hh_t *h, const char *tid, int *random, int *every, long long *last, char *cover, size_t cn, char *used, size_t un) {
  *random = *every = 0;
  *last = 0;
  if (cover) cover[0] = '\0';
  if (used) used[0] = '\0';
  sqlite3_stmt *st = prep(h, "SELECT random, every, last, coalesce(cover,''), coalesce(used,'') FROM hh.folder_cover WHERE title_id=?1");
  if (!st) return -1;
  sqlite3_bind_text(st, 1, tid, -1, SQLITE_TRANSIENT);
  int found = 0;
  if (sqlite3_step(st) == SQLITE_ROW) {
    found = 1;
    *random = sqlite3_column_int(st, 0);
    *every = sqlite3_column_int(st, 1);
    *last = sqlite3_column_int64(st, 2);
    if (cover) snprintf(cover, cn, "%s", (const char *)sqlite3_column_text(st, 3));
    if (used) snprintf(used, un, "%s", (const char *)sqlite3_column_text(st, 4));
  }
  sqlite3_finalize(st);
  return found;
}

static void cover_store(hh_t *h, const char *tid, const char *col, const char *val) {
  char sql[200];
  run1(h, "INSERT OR IGNORE INTO hh.folder_cover(title_id) VALUES(?1)", tid, NULL);
  snprintf(sql, sizeof(sql), "UPDATE hh.folder_cover SET %s=?2 WHERE title_id=?1", col);
  run1(h, sql, tid, val);
}

/* random colour and layout: whether each is on, and the colour/layout picked last (none yet: "" and -1) */
static void cover_extra(hh_t *h, const char *tid, int *rcolor, int *rstyle, char *cur_color, size_t cn, int *cur_style) {
  *rcolor = *rstyle = 0;
  *cur_style = -1;
  cur_color[0] = '\0';
  sqlite3_stmt *st = prep(h, "SELECT rcolor, rstyle, coalesce(cur_color,''), coalesce(cur_style,-1) FROM hh.folder_cover WHERE title_id=?1");
  if (!st) return;
  sqlite3_bind_text(st, 1, tid, -1, SQLITE_TRANSIENT);
  if (sqlite3_step(st) == SQLITE_ROW) {
    *rcolor = sqlite3_column_int(st, 0);
    *rstyle = sqlite3_column_int(st, 1);
    snprintf(cur_color, cn, "%s", (const char *)sqlite3_column_text(st, 2));
    *cur_style = sqlite3_column_int(st, 3);
  }
  sqlite3_finalize(st);
}

static int csv_has(const char *csv, const char *id) {
  size_t l = strlen(id);
  for (const char *p = csv; p && *p;) {
    const char *c = strchr(p, ',');
    size_t n = c ? (size_t)(c - p) : strlen(p);
    if (n == l && !strncmp(p, id, l)) return 1;
    p = c ? c + 1 : NULL;
  }
  return 0;
}

/* how many games a picture style draws (icon_collage): Grid 2x2 4, Stack 4, Feature 6, Single 1, Grid 3x3 9 */
static int cover_slots(int style) {
  switch (style) {
  case 1: return 4;
  case 2: return 6;
  case 3: return 1;
  case 4: return 9;
  default: return 4;
  }
}

/* installed: a tile row for some user, with the install finished where the table says so */
static int game_installed(hh_t *h, const char *tid) {
  char sql[220];
  for (int i = 0; i < h->nusers; i++) {
    char t[80];
    snprintf(t, sizeof(t), "tbl_iconinfo_%s", h->users[i]);
    if (col_exists(h, t, "installStatus"))
      snprintf(sql, sizeof(sql), "SELECT count(*) FROM main.\"%s\" WHERE titleId=?1 AND installStatus=2", t);
    else
      snprintf(sql, sizeof(sql), "SELECT count(*) FROM main.\"%s\" WHERE titleId=?1", t);
    if (count1(h, sql, tid) > 0) return 1;
  }
  return 0;
}

/* the folder's games that are still installed, in the folder's order */
static int cover_members(hh_t *h, const char *tid, char (*ids)[16], int max) {
  int n = 0;
  sqlite3_stmt *st = prep(h, "SELECT title_id FROM hh.folder_items WHERE folder=?1 ORDER BY pos");
  if (!st) return 0;
  sqlite3_bind_text(st, 1, tid, -1, SQLITE_TRANSIENT);
  char (*all)[16] = malloc(COVER_MAX_ITEMS * sizeof(*all));
  int na = 0;
  if (!all) {
    sqlite3_finalize(st);
    return 0;
  }
  while (sqlite3_step(st) == SQLITE_ROW && na < COVER_MAX_ITEMS) {
    const char *it = (const char *)sqlite3_column_text(st, 0);
    if (it) snprintf(all[na++], 16, "%s", it);
  }
  sqlite3_finalize(st);
  for (int i = 0; i < na && n < max; i++)
    if (game_installed(h, all[i])) snprintf(ids[n++], 16, "%s", all[i]);
  free(all);
  return n;
}

static unsigned cover_rnd(void) { /* the same kind of numbers the profile picture list uses */
  static unsigned s;
  if (!s) s = (unsigned)time(NULL) * 2654435761u ^ (unsigned)getpid();
  s ^= s << 13;
  s ^= s >> 17;
  s ^= s << 5;
  return s;
}

static void cover_shuffle(char (*a)[16], int n) {
  for (int i = n - 1; i > 0; i--) {
    int j = (int)(cover_rnd() % (unsigned)(i + 1));
    char t[16];
    memcpy(t, a[i], 16), memcpy(a[i], a[j], 16), memcpy(a[j], t, 16);
  }
}

/* the plain colours a random colour is picked from (not see-through, not PS5 style) */
static const char *const kCoverColors[] = {"white", "gold", "psblue", "blue", "purple", "red", "orange", "green", "teal", "gray", "darkgray", "black"};
#define N_COVER_COLORS ((int)(sizeof(kCoverColors) / sizeof(kCoverColors[0])))

/* another colour: every colour once before any comes again, never the one shown now */
static void cover_new_color(hh_t *h, const char *tid) {
  char used[256] = "", cur[16] = "";
  int rc, rs, cs;
  cover_extra(h, tid, &rc, &rs, cur, sizeof(cur), &cs);
  sqlite3_stmt *st = prep(h, "SELECT coalesce(used_colors,'') FROM hh.folder_cover WHERE title_id=?1");
  if (st) {
    sqlite3_bind_text(st, 1, tid, -1, SQLITE_TRANSIENT);
    if (sqlite3_step(st) == SQLITE_ROW) snprintf(used, sizeof(used), "%s", (const char *)sqlite3_column_text(st, 0));
    sqlite3_finalize(st);
  }
  const char *cand[N_COVER_COLORS];
  int n = 0;
  for (int i = 0; i < N_COVER_COLORS; i++)
    if (!csv_has(used, kCoverColors[i]) && strcmp(kCoverColors[i], cur)) cand[n++] = kCoverColors[i];
  if (!n) { /* all shown: a new round */
    used[0] = '\0';
    for (int i = 0; i < N_COVER_COLORS; i++)
      if (strcmp(kCoverColors[i], cur)) cand[n++] = kCoverColors[i];
  }
  const char *pick = cand[cover_rnd() % (unsigned)n];
  size_t ul = strlen(used);
  snprintf(used + ul, sizeof(used) - ul, "%s%s", ul ? "," : "", pick);
  cover_store(h, tid, "used_colors", used);
  cover_store(h, tid, "cur_color", pick);
}

/* another layout, never the one shown now; Single (3) is left out: one game is no collage */
static void cover_new_style(hh_t *h, const char *tid) {
  char cur[16];
  int rc, rs, cs;
  cover_extra(h, tid, &rc, &rs, cur, sizeof(cur), &cs);
  static const int kStyles[] = {0, 1, 2, 4}; /* Grid 2x2, Stack, Feature, Grid 3x3 */
  int cand[4], n = 0;
  for (int i = 0; i < 4; i++)
    if (kStyles[i] != cs) cand[n++] = kStyles[i];
  char v[8];
  snprintf(v, sizeof(v), "%d", cand[cover_rnd() % (unsigned)n]);
  cover_store(h, tid, "cur_style", v);
}

/* a new random pick of up to k games (games not shown yet in this round first) into out; stores cover and used */
static int cover_new_pick(hh_t *h, const char *tid, char (*mem)[16], int nm, char (*out)[16], int k) {
  const size_t usz = COVER_MAX_ITEMS * 16 + 16;
  char *used = malloc(usz);
  char (*cand)[16] = malloc(COVER_MAX_ITEMS * sizeof(*cand));
  if (!used || !cand) {
    free(used), free(cand);
    return 0;
  }
  int r, e;
  long long l;
  cover_read(h, tid, &r, &e, &l, NULL, 0, used, usz);
  int nc = 0, n = 0;
  for (int i = 0; i < nm; i++)
    if (!csv_has(used, mem[i])) memcpy(cand[nc++], mem[i], 16);
  cover_shuffle(cand, nc);
  for (int i = 0; i < nc && n < k; i++) memcpy(out[n++], cand[i], 16);
  if (n < k && n < nm) { /* everyone was shown: a new round, with the rest taken from the games not picked just now */
    used[0] = '\0';
    nc = 0;
    for (int i = 0; i < nm; i++) {
      int taken = 0;
      for (int j = 0; j < n && !taken; j++) taken = !strcmp(out[j], mem[i]);
      if (!taken) memcpy(cand[nc++], mem[i], 16);
    }
    cover_shuffle(cand, nc);
    for (int i = 0; i < nc && n < k; i++) memcpy(out[n++], cand[i], 16);
  }
  /* the picked games join this round's list (the ones from a new round start it) */
  for (int i = 0; i < n; i++)
    if (!csv_has(used, out[i])) {
      size_t ul = strlen(used);
      snprintf(used + ul, usz - ul, "%s%s", ul ? "," : "", out[i]);
    }
  /* all games shown: the next pick starts a new round */
  int all = 1;
  for (int i = 0; i < nm && all; i++) all = csv_has(used, mem[i]);
  if (all) used[0] = '\0';
  cover_store(h, tid, "used", used);
  free(used), free(cand);
  return n;
}

/* the games to draw on the cover (up to max), and they are kept as the folder's cover */
static int cover_games(hh_t *h, const char *tid, char (*out)[16], int max) {
  char (*mem)[16] = malloc(COVER_MAX_ITEMS * sizeof(*mem));
  if (!mem) return 0;
  int nm = cover_members(h, tid, mem, COVER_MAX_ITEMS);
  int random, every, n = 0;
  long long last;
  char cover[ICON_COLLAGE_MAX * 16 + 16];
  cover_read(h, tid, &random, &every, &last, cover, sizeof(cover), NULL, 0);
  int k = nm < max ? nm : max;
  if (random) {
    /* the games picked last time that are still in the folder and installed */
    for (int i = 0; i < nm && n < k; i++)
      if (csv_has(cover, mem[i])) memcpy(out[n++], mem[i], 16);
    if (n < k) { /* a first pick, or a game on it is gone: pick again */
      n = cover_new_pick(h, tid, mem, nm, out, k);
    }
  } else {
    for (int i = 0; i < k; i++) memcpy(out[n++], mem[i], 16);
  }
  char drawn[ICON_COLLAGE_MAX * 16 + 16] = "";
  for (int i = 0; i < n; i++) {
    size_t dl = strlen(drawn);
    snprintf(drawn + dl, sizeof(drawn) - dl, "%s%s", dl ? "," : "", out[i]);
  }
  cover_store(h, tid, "cover", drawn);
  free(mem);
  return n;
}

static int write_tile(hh_t *h, const char *tid) {
  char name[FOLDER_NAME_MAX * 2] = "", color[16] = "blue";
  int custom = 0, style = 0;
  sqlite3_stmt *st = prep(h, "SELECT name, color, custom_icon, style FROM hh.folders WHERE title_id=?1");
  if (!st) return -1;
  sqlite3_bind_text(st, 1, tid, -1, SQLITE_TRANSIENT);
  if (sqlite3_step(st) == SQLITE_ROW) {
    snprintf(name, sizeof(name), "%s", (const char *)sqlite3_column_text(st, 0));
    snprintf(color, sizeof(color), "%s", (const char *)sqlite3_column_text(st, 1));
    custom = sqlite3_column_int(st, 2);
    style = sqlite3_column_int(st, 3);
  }
  sqlite3_finalize(st);
  if (!name[0]) {
    ferr(h, "Folder %s not found.", tid);
    return -1;
  }
  { /* random colour and layout on the cover, picked by cover_new_color/style; the folder's own ones stay saved */
    int rc, rs, cs;
    char cc[16];
    cover_extra(h, tid, &rc, &rs, cc, sizeof(cc), &cs);
    if (rc && !cc[0]) { cover_new_color(h, tid); cover_extra(h, tid, &rc, &rs, cc, sizeof(cc), &cs); }
    if (rs && cs < 0) { cover_new_style(h, tid); cover_extra(h, tid, &rc, &rs, cc, sizeof(cc), &cs); }
    if (rc && cc[0]) snprintf(color, sizeof(color), "%s", cc);
    if (rs && cs >= 0) style = cs;
  }

  char dir[400], path[520];
  snprintf(dir, sizeof(dir), "%s/%s/sce_sys", F.app_dir, tid);
  mkdirs(dir);

  snprintf(path, sizeof(path), "%s/param.json", dir);
  if (write_param(h, tid, name, path)) return -1;

  /* icon0.png: custom picture or a collage of the first four games */
  unsigned char *png = NULL;
  size_t png_len = 0;
  char cpath[400];
  custom_icon_path(tid, cpath, sizeof(cpath));
  unsigned char *raw = NULL;
  size_t raw_len = 0;
  if (custom && read_file(cpath, &raw, &raw_len) == 0) {
    /* a transparent picture goes on the folder's colour */
    if (icon_flatten(raw, raw_len, color, &png, &png_len)) png = NULL;
    free(raw);
  }
  if (!png) {
    char paths[ICON_COLLAGE_MAX][512];
    const char *ptrs[ICON_COLLAGE_MAX] = {NULL};
    char games[ICON_COLLAGE_MAX][16];
    int n = cover_games(h, tid, games, cover_slots(style)); /* installed games only; random ones if that is on */
    for (int i = 0; i < n; i++)
      if (hh_icon_path(h, games[i], paths[i], sizeof(paths[i])) == 0) ptrs[i] = paths[i];
    if (icon_collage(ptrs, n, color, style, &png, &png_len)) {
      ferr(h, "Couldn't draw the folder icon.%s", "");
      return -1;
    }
  }
  snprintf(path, sizeof(path), "%s/icon0.png", dir);
  int rc = write_file(path, png, png_len);
  free(png);
  if (rc) {
    ferr(h, "Couldn't write %.400s.", path);
    return -1;
  }

  /* pic0.dds: the background, if the folder has one */
  char bg[400];
  bg_dds_path(tid, bg, sizeof(bg));
  snprintf(path, sizeof(path), "%s/pic0.dds", dir);
  unsigned char *dds = NULL;
  size_t dds_len = 0;
  if (read_file(bg, &dds, &dds_len) == 0) {
    rc = write_file(path, dds, dds_len);
    free(dds);
    if (rc) {
      ferr(h, "Couldn't write %.400s.", path);
      return -1;
    }
  } else {
    unlink(path);
  }
  return 0;
}

/* Install later: while on, install_tile only writes the tile's files and remembers the folder. One call to
 * folders_install_pending() then registers them all. On the console the installer handles every tile
 * folder in one pass anyway (about 90 s), so doing it once beats doing it per folder, per picture and
 * per background. Per thread, so a menu save running at the same time isn't affected. */
static __thread int t_defer;
static __thread char t_pend[FOLDER_MAX][16];
static __thread int t_npend;

void folders_defer_install(int on) { t_defer = on; }

/* Ends a "write the files now, install in a later step" request: forgets what was postponed on this thread
 * (the later request installs the tile itself). */
void folders_forget_pending(void) {
  t_defer = 0;
  t_npend = 0;
}

/* A change stamp of what other tools touch while they register games: the home screen database and the
 * apps folder (ShadowMount+ stages a new game's folder in it, PS4 Mount and the console write the database). */
static long long activity_stamp(void) {
  struct stat a, b;
  long long v = 0;
  if (F.app_db[0] && stat(F.app_db, &a) == 0)
    v += (long long)a.st_mtim.tv_sec * 1000000007LL + a.st_mtim.tv_nsec + (long long)a.st_size;
  if (stat(F.app_dir, &b) == 0) v += (long long)b.st_mtim.tv_sec * 999983LL + b.st_mtim.tv_nsec;
  return v;
}

/* Before an install: if another tool is registering games right now (the database or the apps folder keeps
 * changing), wait until it has been still for 4 seconds, at most 30 seconds. Starting our own install in the
 * middle of its install-all could make the console skip games or tiles. On a quiet console this costs 1 second. */
static void wait_for_other_tools(void) {
  const char *skip = getenv("HH_NO_QUIET_WAIT");
  if (skip && skip[0]) return;
  { /* with a game open the database is never still, and the install is the plain one anyway */
    char gt[64];
    uint32_t gid;
    if (plat_running_game(gt, sizeof(gt), &gid) == 0) return;
  }
  long long last = activity_stamp();
  long t0 = now_ms(), still_since = t0;
  int waited_for_others = 0;
  for (;;) {
    usleep(500000);
    long long cur = activity_stamp();
    long now = now_ms();
    if (cur != last) {
      last = cur;
      still_since = now;
      if (!waited_for_others) hh_log("folder install: another tool is writing to the home screen database or the apps folder, waiting for it to finish first");
      waited_for_others = 1;
    }
    if (!waited_for_others && now - t0 >= 1000) return;       /* nothing going on */
    if (now - still_since >= 4000) break;                      /* it has been quiet */
    if (now - t0 >= 30000) {
      hh_log("folder install: the database was still changing after 30 s, going ahead");
      return;
    }
  }
  if (waited_for_others) hh_log("folder install: quiet again after %ld ms, going ahead", now_ms() - t0);
}

/* For finding out why an install is sometimes slow (93 s: the console went through every game): what the
 * console can see of this tile just before the install, and what happened to the same number lately. */
static char g_meta_dir[256]; /* (set below) */
static char g_del_id[8][16];
static time_t g_del_at[8];
static int g_del_next;
static long g_last_inst_end_ms; /* when the last folder install returned */
static long g_last_inst_took_ms;

/* A deleted folder's number is not used again for a while: the one slow install (105 s) in the log reused a number
 * that was deleted 76 s earlier, every fast one used a number deleted 7 minutes or more before (or never). The
 * times are kept in a file so a restart doesn't forget them. For testing: 10 minutes (24 hours later, maybe). */
#define FOLDER_ID_WAIT_S 600
static long id_wait_s(void) {
  const char *e = getenv("HH_ID_WAIT_S"); /* tests */
  return e && e[0] ? atol(e) : FOLDER_ID_WAIT_S;
}
static void id_wait_path(char *out, size_t n) { snprintf(out, n, "%s/folders/deleted_numbers.txt", F.data_dir); }

static void note_folder_deleted(const char *tid) {
  snprintf(g_del_id[g_del_next], sizeof(g_del_id[0]), "%s", tid);
  g_del_at[g_del_next] = time(NULL);
  g_del_next = (g_del_next + 1) % 8;
  char path[300], dir[300];
  id_wait_path(path, sizeof(path));
  snprintf(dir, sizeof(dir), "%s/folders", F.data_dir);
  mkdirs(dir);
  /* keep the lines that are still within the wait, add this one */
  char keep[1024] = "";
  size_t kl = 0;
  FILE *f = fopen(path, "r");
  time_t now = time(NULL);
  long wait = id_wait_s();
  if (f) {
    char line[64], id[16];
    long long at;
    while (fgets(line, sizeof(line), f)) {
      if (sscanf(line, "%15s %lld", id, &at) == 2 && strcmp(id, tid) && now - (time_t)at < wait && kl + 40 < sizeof(keep))
        kl += (size_t)snprintf(keep + kl, sizeof(keep) - kl, "%s %lld\n", id, at);
    }
    fclose(f);
  }
  if (kl + 40 < sizeof(keep)) kl += (size_t)snprintf(keep + kl, sizeof(keep) - kl, "%s %lld\n", tid, (long long)now);
  write_file(path, keep, kl);
}

/* A folder number is never used twice: a number that was deleted and installed again made the console's slow
 * install (about 100 s, every game registered again one by one), and the 10-minute wait before using it again
 * wasn't enough (34 minutes later it was still slow). <data>/folders/last_number.txt keeps the highest number used;
 * a new folder gets a number above it and above every folder number the console still has anything for (the home
 * screen database, appinfo.db, the apps folder, the appmeta folder, the list of deleted numbers). */
static void last_number_path(char *out, size_t n) { snprintf(out, n, "%s/folders/last_number.txt", F.data_dir); }

static int num_of(const char *t) { return t && strlen(t) == 9 && !strncmp(t, FOLDER_PREFIX, 4) && hh_valid_tid(t) ? atoi(t + 4) : 0; }

static int dir_max_folder(const char *dir) {
  int mx = 0;
  DIR *d = dir && dir[0] ? opendir(dir) : NULL;
  struct dirent *e;
  while (d && (e = readdir(d)))
    if (num_of(e->d_name) > mx) mx = num_of(e->d_name);
  if (d) closedir(d);
  return mx;
}

static int highest_folder_number(hh_t *h, const char **from) {
  int mx = 0, v;
  *from = "none";
  char path[300], line[64], id[16];
  last_number_path(path, sizeof(path));
  FILE *f = fopen(path, "r");
  if (f) {
    if (fgets(line, sizeof(line), f) && (mx = atoi(line)) > 0) *from = "the last number used";
    fclose(f);
  }
  const char *sql[2] = {"SELECT title_id FROM hh.folders", "SELECT titleId FROM main.tbl_contentinfo WHERE titleId LIKE 'HHFD%'"};
  for (int i = 0; i < 2; i++) {
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(h->db, sql[i], -1, &st, NULL) != SQLITE_OK) continue;
    while (sqlite3_step(st) == SQLITE_ROW)
      if ((v = num_of((const char *)sqlite3_column_text(st, 0))) > mx) {
        mx = v;
        *from = i ? "the home screen database" : "the folder list";
      }
    sqlite3_finalize(st);
  }
  if ((v = sysredirect_appinfo_max_folder()) > mx) { mx = v; *from = "appinfo.db"; }
  if ((v = dir_max_folder(F.app_dir)) > mx) { mx = v; *from = "the apps folder"; }
  if ((v = dir_max_folder(g_meta_dir)) > mx) { mx = v; *from = "the appmeta folder"; }
  id_wait_path(path, sizeof(path));
  if ((f = fopen(path, "r"))) {
    long long at;
    while (fgets(line, sizeof(line), f))
      if (sscanf(line, "%15s %lld", id, &at) == 2 && (v = num_of(id)) > mx) { mx = v; *from = "the deleted numbers"; }
    fclose(f);
  }
  return mx;
}

static void note_last_number(int n) {
  char path[300], dir[300], txt[32];
  snprintf(dir, sizeof(dir), "%s/folders", F.data_dir);
  mkdirs(dir);
  last_number_path(path, sizeof(path));
  int k = snprintf(txt, sizeof(txt), "%d\n", n);
  write_file(path, txt, (size_t)k);
}

/* A look only, to find out why a deleted folder's tile can stay on the screen: where the tile still is, in the
 * databases and on disk, at a moment after the delete. */
void folders_log_delete_state(hh_t *h, const char *label) {
  int last = (g_del_next + 7) % 8;
  const char *tid = g_del_id[last];
  if (!tid[0]) return;
  long long ic = 0, ci = 0, cm = 0, ct = 0;
  char cid[64], sql[200], t[80];
  snprintf(cid, sizeof(cid), "cid:local:%s", tid);
  for (int i = 0; i < h->nusers; i++) {
    snprintf(t, sizeof(t), "tbl_iconinfo_%s", h->users[i]);
    if (table_exists(h, t)) {
      snprintf(sql, sizeof(sql), "SELECT count(*) FROM main.\"%s\" WHERE titleId=?1", t);
      ic += count1(h, sql, tid);
    }
    snprintf(t, sizeof(t), "tbl_concepticoninfo_%s", h->users[i]);
    if (table_exists(h, t)) {
      snprintf(sql, sizeof(sql), "SELECT count(*) FROM main.\"%s\" WHERE localConceptId=?1", t);
      ci += count1(h, sql, cid);
    }
  }
  if (table_exists(h, "tbl_conceptmetadata")) cm = count1(h, "SELECT count(*) FROM main.tbl_conceptmetadata WHERE localConceptId=?1", cid);
  if (table_exists(h, "tbl_contentinfo")) ct = count1(h, "SELECT count(*) FROM main.tbl_contentinfo WHERE titleId=?1", tid);
  char dir[420], mp[600] = "";
  struct stat sb;
  snprintf(dir, sizeof(dir), "%s/%s", F.app_dir, tid);
  if (g_meta_dir[0]) snprintf(mp, sizeof(mp), "%s/%s", g_meta_dir, tid);
  hh_log("folder %s: after the delete (%s): rows iconinfo %lld, concepticoninfo %lld, conceptmetadata %lld, contentinfo %lld; directory %s, appmeta copy %s",
         tid, label, ic, ci, cm, ct, stat(dir, &sb) == 0 ? "yes" : "no", mp[0] && stat(mp, &sb) == 0 ? "yes" : "no");
}

/* a title's name from its own files (read-only): param.json's first titleName, or TITLE in param.sfo */
static void app_name(const char *tid, char *out, size_t n) {
  char p[600];
  out[0] = 0;
  snprintf(p, sizeof(p), "%s/%s/sce_sys/param.json", F.app_dir, tid);
  FILE *f = fopen(p, "rb");
  if (f) {
    char buf[16384];
    size_t len = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[len] = 0;
    char *k = strstr(buf, "\"titleName\"");
    char *q = k ? strchr(k + 11, '"') : NULL;
    if (q) {
      q++;
      size_t i = 0;
      while (q[i] && q[i] != '"' && i + 1 < n) {
        out[i] = q[i];
        i++;
      }
      out[i] = 0;
      if (out[0]) return;
    }
  }
  snprintf(p, sizeof(p), "%s/%s/sce_sys/param.sfo", F.app_dir, tid);
  f = fopen(p, "rb");
  if (!f) return;
  static unsigned char sfo[65536];
  size_t len = fread(sfo, 1, sizeof(sfo), f);
  fclose(f);
  if (len < 20 || memcmp(sfo, "\0PSF", 4)) return;
  uint32_t kt = sfo[8] | sfo[9] << 8 | sfo[10] << 16 | (uint32_t)sfo[11] << 24;
  uint32_t dt = sfo[12] | sfo[13] << 8 | sfo[14] << 16 | (uint32_t)sfo[15] << 24;
  uint32_t ne = sfo[16] | sfo[17] << 8 | sfo[18] << 16 | (uint32_t)sfo[19] << 24;
  for (uint32_t i = 0; i < ne && 20 + i * 16 + 16 <= len; i++) {
    const unsigned char *x = sfo + 20 + i * 16;
    uint32_t ko = x[0] | x[1] << 8, dl = x[4] | x[5] << 8 | x[6] << 16 | (uint32_t)x[7] << 24;
    uint32_t dof = x[12] | x[13] << 8 | x[14] << 16 | (uint32_t)x[15] << 24;
    if (kt + ko + 6 > len || dt + dof + dl > len) break;
    if (!memcmp(sfo + kt + ko, "TITLE", 6)) {
      size_t c = dl < n - 1 ? dl : n - 1;
      memcpy(out, sfo + dt + dof, c);
      out[c] = 0;
      for (size_t j = 0; j < c; j++)
        if (out[j] == '\n' || out[j] == '\r') out[j] = ' ';
      return;
    }
  }
}

void folders_log_leftovers(hh_t *h, const char *label) {
  char list[600] = "";
  int n = 0, shown = 0;
  DIR *d = opendir(F.app_dir);
  if (!d) return;
  /* at start-up also every one of them with its name in leftover_apps.txt (read-only): titles whose files are
   * still in the apps folder come back as tiles whenever a tool has the console register games again */
  FILE *lf = NULL;
  if (!strcmp(label, "start-up")) {
    char lp[400];
    snprintf(lp, sizeof(lp), "%s/leftover_apps.txt", F.data_dir);
    lf = fopen(lp, "w");
    if (lf) fprintf(lf, "Folders in the apps folder without a tile on the home screen (read-only list, made at start-up):\n");
  }
  struct dirent *e;
  while ((e = readdir(d))) {
    if (e->d_name[0] == '.' || !hh_valid_tid(e->d_name)) continue;
    if (tile_present(h, e->d_name)) continue;
    n++;
    if (lf) {
      char nm[200];
      app_name(e->d_name, nm, sizeof(nm));
      fprintf(lf, "%s  %s\n", e->d_name, nm[0] ? nm : "(no name found)");
    }
    size_t l = strlen(list);
    if (l + strlen(e->d_name) + 2 < sizeof(list)) {
      snprintf(list + l, sizeof(list) - l, "%s%s", l ? " " : "", e->d_name);
      shown++;
    }
  }
  closedir(d);
  hh_log("%s: %d folder(s) in the apps folder without a tile in app.db%s%s", label, n, n ? ": " : "", list);
  int empty = 0;
  if (lf) {
    /* the other way round: tiles with nothing behind them (no folder where the tile says its files are, or none in
     * the apps folder): old entries a tool's registering brought back as empty tiles. Not our folder tiles, not the
     * console's own (NPXS), read-only. */
    /* every tile the console keeps: its content list and each user's own home screen list (an empty tile can be in
     * a user's list only) */
    int has_path = col_exists(h, "tbl_contentinfo", "metaDataPath");
    char sql[2000];
    snprintf(sql, sizeof(sql), "SELECT titleId, titleName, %s FROM main.tbl_contentinfo", has_path ? "metaDataPath" : "NULL");
    for (int u = 0; u < h->nusers; u++) {
      char t[80];
      snprintf(t, sizeof(t), "tbl_iconinfo_%s", h->users[u]);
      if (!table_exists(h, t)) continue;
      size_t l = strlen(sql);
      snprintf(sql + l, sizeof(sql) - l, " UNION SELECT titleId, titleName, NULL FROM main.\"%s\" WHERE titleId NOT IN (SELECT titleId FROM main.tbl_contentinfo)", t);
    }
    sqlite3_stmt *q = prep(h, sql);
    while (q && sqlite3_step(q) == SQLITE_ROW) {
      const char *tid = (const char *)sqlite3_column_text(q, 0), *nm = (const char *)sqlite3_column_text(q, 1);
      const char *mp = (const char *)sqlite3_column_text(q, 2);
      if (!tid || !hh_valid_tid(tid) || !strncmp(tid, "NPXS", 4) || folders_is_folder(tid)) continue;
      char dir[600];
      struct stat sb;
      if (mp && *mp) {
        snprintf(dir, sizeof(dir), "%s", mp);
        char *e2 = strstr(dir, "/sce_sys");
        if (e2) *e2 = 0;
      } else
        snprintf(dir, sizeof(dir), "%s/%s", F.app_dir, tid);
      if (stat(dir, &sb) == 0) continue;
      if (!empty) fprintf(lf, "\nTiles on the home screen with nothing behind them (no folder at %s or where the tile says):\n", F.app_dir);
      fprintf(lf, "%s  %s  (looked for %s)\n", tid, nm && *nm ? nm : "(no name)", dir);
      empty++;
    }
    if (q) sqlite3_finalize(q);
    fclose(lf);
    if (n || empty) hh_log("%s: the list with their names is in leftover_apps.txt (%d tile(s) with nothing behind them)", label, empty);
  }
  (void)shown;
}

static void log_install_state(hh_t *h, const char *tid) {
  char p[420], del[64] = "never deleted in this run";
  struct stat sb;
  time_t now = time(NULL);
  for (int i = 0; i < 8; i++)
    if (g_del_at[i] && !strcmp(g_del_id[i], tid)) {
      snprintf(del, sizeof(del), "deleted %ld s ago", (long)(now - g_del_at[i]));
      break;
    }
  snprintf(p, sizeof(p), "%s/%s", F.app_dir, tid);
  int dir = stat(p, &sb) == 0;
  snprintf(p, sizeof(p), "%s/%s", g_meta_dir, tid);
  int meta = g_meta_dir[0] && stat(p, &sb) == 0;
  int dirs = 0, hhdirs = 0;
  DIR *d = opendir(F.app_dir);
  if (d) {
    struct dirent *e;
    while ((e = readdir(d))) {
      if (e->d_name[0] == '.') continue;
      dirs++;
      if (!strncmp(e->d_name, "HHFD", 4)) hhdirs++;
    }
    closedir(d);
  }
  char last[80] = "no earlier install in this run";
  if (g_last_inst_end_ms)
    snprintf(last, sizeof(last), "the last install ended %ld s ago and took %ld ms", (now_ms() - g_last_inst_end_ms) / 1000,
             g_last_inst_took_ms);
  hh_log("install check %s: tile in app.db before: %s; own folder %s, appmeta copy %s; %d entries in the apps folder (%d of them folders); %s; %s",
         tid, tile_present(h, tid) ? "yes" : "no", dir ? "yes" : "no", meta ? "yes" : "no", dirs, hhdirs, del, last);
  folders_log_leftovers(h, "install check");
}

/* Writes the files, registers the tile and puts it on its tab. */
static int g_soft_ok;
int folders_take_soft_ok(void) {
  int v = g_soft_ok;
  g_soft_ok = 0;
  return v;
}

/* A folder tile the console didn't take: the other ways, each once per run, the first that works is kept. */
static int g_ways_tried; /* the ways tried in this run that didn't work (bits 1 << way) */
static int write_tile(hh_t *h, const char *tid);
static int install_other_ways(hh_t *h, const char *tid) {
  int was = way_now();
  if (!(g_ways_tried & (1 << was))) {
    /* the same way once more first: a tile the console missed once (another tool busy at the same time) must not
     * change how folders are installed on this console */
    g_ways_tried |= 1 << was;
    int err = plat_app_install(tid, F.app_dir);
    for (int waited = 0; !err && waited < 40 && !tile_present(h, tid); waited++) usleep(200000);
    if (tile_present(h, tid)) {
      g_ways_tried &= ~(1 << was);
      return 1;
    }
  }
  static const int order[6] = {1, 2, 3, 4, 5, 0};
  for (int k = 0; k < 6; k++) {
    int w = order[k];
    if (g_ways_tried & (1 << w)) continue;
    g_ways_tried |= 1 << w;
    g_way = w;
    plat_install_set_nocover(way_nocover(w));
    if (write_tile(h, tid)) continue;
    int err = plat_app_install(tid, F.app_dir);
    int waited = 0;
    for (; !err && waited < 40 && !tile_present(h, tid); waited++) usleep(200000);
    if (tile_present(h, tid)) {
      char p[600];
      snprintf(p, sizeof(p), "%s/install_way.txt", F.data_dir);
      FILE *f = fopen(p, "w");
      if (f) {
        fprintf(f, "%d\n", w);
        fclose(f);
      }
      hh_log("folder install: %s wasn't registered %s, it is %s: used for folders on this console from now on", tid, way_name(was), way_name(w));
      return 1;
    }
  }
  g_way = was;
  plat_install_set_nocover(way_nocover(was));
  write_tile(h, tid);
  hh_log("folder install: %s isn't registered by this console in any of the ways HSM knows", tid);
  return 0;
}

static int install_tile_inner(hh_t *h, const char *tid, char *note, size_t notesz) {
  plat_install_set_nocover(way_nocover(way_now()));
  if (write_tile(h, tid)) {
    hh_log("folder %s: writing tile files failed: %s", tid, h->err);
    return -1;
  }
  hh_log("folder %s: tile files written to %s/%s", tid, F.app_dir, tid);
  if (t_defer) {
    int known = 0;
    for (int i = 0; i < t_npend; i++)
      if (!strcmp(t_pend[i], tid)) known = 1;
    if (!known && t_npend < FOLDER_MAX) snprintf(t_pend[t_npend++], 16, "%s", tid);
    hh_log("folder %s: install postponed (%d folder(s) waiting for one install)", tid, t_npend);
    return 0;
  }
  wait_for_other_tools();
  log_install_state(h, tid);
  long t_inst = now_ms();
  int err = plat_app_install(tid, F.app_dir);
  g_last_inst_took_ms = now_ms() - t_inst;
  g_last_inst_end_ms = now_ms();
  hh_log("folder %s: app install returned 0x%08X after %ld ms", tid, (unsigned)err, g_last_inst_took_ms);
  if (err) {
    char msg[64];
    snprintf(msg, sizeof(msg), "0x%08X", (unsigned)err);
    ferr(h, "The console refused to add the folder tile (error %s).", msg);
    return -1;
  }
  char tab[16] = "games";
  sqlite3_stmt *st = prep(h, "SELECT tab FROM hh.folders WHERE title_id=?1");
  if (st) {
    sqlite3_bind_text(st, 1, tid, -1, SQLITE_TRANSIENT);
    if (sqlite3_step(st) == SQLITE_ROW) snprintf(tab, sizeof(tab), "%s", sqlite3_column_text(st, 0));
    sqlite3_finalize(st);
  }
  /* the system adds the tile to app.db shortly after installing */
  int waited = 0;
  for (; waited < 40 && !tile_present(h, tid); waited++) usleep(200000);
  hh_log("folder %s: tile in app.db=%d after %d ms", tid, tile_present(h, tid), waited * 200);
  if (!tile_present(h, tid)) install_other_ways(h, tid);
  if (!tile_present(h, tid)) {
    if (note) snprintf(note, notesz, "The tile was installed but hasn't appeared yet. Restart the PS5 if it doesn't show up.");
    return 0;
  }
  int moved = place_tile(h, tid, tab);
  hh_log("folder %s: placed on %s tab (changed=%d)", tid, tab, moved);
  return 0;
}

/* The whole install runs with the folder gate closed: the put-back of names, the re-hide, the folder repair and
 * "folders first" must not write to the database while the console is busy with the tile (an install took 12 to
 * 32 s with them running, 6 s without). */
static int (*g_rehide_cb)(hh_t *h);
static void (*g_watch_run)(volatile int *stop, const char *tid);
void folders_set_install_watch(void (*run)(volatile int *stop, const char *tid)) { g_watch_run = run; }
/* called by the install thread of the menu itself, before the watch starts and after it has ended (sqlite is not used by two threads at once) */
static void (*g_tiles_cb)(const char *tid, int after);
void folders_set_install_tiles(void (*cb)(const char *tid, int after)) { g_tiles_cb = cb; }
struct watch_arg { volatile int stop; char tid[16]; };
static void *watch_thread(void *p) {
  struct watch_arg *a = p;
  g_watch_run(&a->stop, a->tid);
  return NULL;
}
void folders_set_rehide(int (*cb)(hh_t *h)) { g_rehide_cb = cb; }

static int install_tile(hh_t *h, const char *tid, char *note, size_t notesz) {
  folders_hold(1);
  struct watch_arg wa = {0, ""};
  snprintf(wa.tid, sizeof(wa.tid), "%s", tid);
  pthread_t wt;
  if (g_tiles_cb) g_tiles_cb(tid, 0);
  int watching = g_watch_run && hh_thread(&wt, watch_thread, &wa, HH_STACK_MID) == 0;
  int rc = install_tile_inner(h, tid, note, notesz);
  if (watching) {
    wa.stop = 1;
    pthread_join(wt, NULL);
  }
  if (g_tiles_cb) g_tiles_cb(tid, 1);
  folders_hold(0);
  /* The install makes the console show the games of the folders again. Hide them again at once, before the home
   * screen has drawn them, instead of leaving it to the background check a few seconds later. */
  if (rc == 0 && g_rehide_cb) {
    long t0 = now_ms();
    int n = g_rehide_cb(h);
    hh_log("folder %s: %d game(s) of the folders hidden again right after the install (%ld ms)", tid, n, now_ms() - t0);
  }
  return rc;
}

static void folder_tab(hh_t *h, const char *tid, char *tab, size_t n);



/* After a bulk install: wait until the home screen database and the apps folder have been still for 8 seconds
 * (at most 150 s). The console is still working through the changed tiles until then. */
static void wait_console_settled(void) {
  const char *skip = getenv("HH_NO_QUIET_WAIT");
  if (skip && skip[0]) return;
  long long last = activity_stamp();
  long t0 = now_ms(), still = t0;
  for (;;) {
    usleep(500000);
    long long cur = activity_stamp();
    long now = now_ms();
    if (cur != last) {
      last = cur;
      still = now;
    }
    if (now - still >= 8000) break;
    if (now - t0 >= 150000) {
      hh_log("folders: the console was still busy after 150 s, going on");
      return;
    }
  }
  hh_log("folders: the console was quiet again after %ld ms", now_ms() - t0);
}

static long file_size_or(const char *p) {
  struct stat st;
  return stat(p, &st) == 0 ? (long)st.st_size : -1;
}

/* What the console made of a folder tile's pictures, for the log (and a stale database entry for a folder without a
 * background is cleared). */
static void diag_folder_pictures(hh_t *h, const char *tid) {
  char a[600], m1[600], m2[600];
  snprintf(a, sizeof(a), "%s/%s/sce_sys/pic0.dds", F.app_dir, tid);
  snprintf(m1, sizeof(m1), "%s/%s/pic0.dds", g_meta_dir, tid);
  snprintf(m2, sizeof(m2), "%s/%s/pic0.png", g_meta_dir, tid);
  long sa = file_size_or(a);
  hh_log("folders: %s pictures: tile pic0.dds %ld, appmeta pic0.dds %ld, pic0.png %ld", tid, sa, g_meta_dir[0] ? file_size_or(m1) : -2,
         g_meta_dir[0] ? file_size_or(m2) : -2);
  custom_folder_bg_check(h, tid, sa < 0);
}

/* Registers every folder tile that install_tile postponed, with one installer call, then puts each on
 * its tab. A folder the installer didn't pick up (a console where it installs one title at a time) gets
 * its own call. Returns the number of folders that could not be registered (0 = all fine). */
int folders_install_pending(hh_t *h) {
  int n = t_npend, bad = 0;
  char ids[FOLDER_MAX][16];
  memcpy(ids, t_pend, sizeof(ids));
  t_npend = 0;
  if (n == 0) return 0;
  hh_log("folders: registering %d folder tile(s) with one install", n);
  plat_install_set_nocover(way_nocover(way_now()));
  wait_for_other_tools();
  log_install_state(h, ids[0]);
  long t0 = now_ms();
  int err = plat_app_install_many((const char (*)[16])ids, n, F.app_dir);
  g_last_inst_took_ms = now_ms() - t0;
  g_last_inst_end_ms = now_ms();
  hh_log("folders: the install returned 0x%08X after %ld ms", (unsigned)err, g_last_inst_took_ms);
  for (int i = 0; i < n; i++) {
    int waited = 0;
    if (!err || i > 0) {
      int max = i == 0 ? 40 : 10; /* the first has waited for the others already */
      for (; waited < max && !tile_present(h, ids[i]); waited++) usleep(200000);
    }
    if (!tile_present(h, ids[i])) {
      int e2 = plat_app_install(ids[i], F.app_dir); /* its own call */
      hh_log("folders: %s was not picked up, installing it by itself: 0x%08X", ids[i], (unsigned)e2);
      for (waited = 0; !e2 && waited < 40 && !tile_present(h, ids[i]); waited++) usleep(200000);
    }
    if (!tile_present(h, ids[i])) install_other_ways(h, ids[i]);
    if (!tile_present(h, ids[i])) {
      bad++;
      hh_log("folders: %s is not in app.db after the install", ids[i]);
      continue;
    }
    char tab[16];
    folder_tab(h, ids[i], tab, sizeof(tab));
    place_tile(h, ids[i], tab);
  }
  /* The install call returns after the console has dealt with one tile; with several changed tiles it keeps going
   * on its own for a while (up to a minute and a half), and a home screen restart before it is done leaves the
   * later tiles with their old pictures. So wait until it has been quiet for a while. */
  if (n > 1) wait_console_settled();
  for (int i = 0; i < n; i++) diag_folder_pictures(h, ids[i]);
  hh_log("folders: %d of %d folder tile(s) registered in %ld ms", n - bad, n, now_ms() - t0);
  return bad;
}

/* The tab the folder is set to live on. */
static void folder_tab(hh_t *h, const char *tid, char *tab, size_t n) {
  snprintf(tab, n, "games");
  sqlite3_stmt *st = prep(h, "SELECT tab FROM hh.folders WHERE title_id=?1");
  if (!st) return;
  sqlite3_bind_text(st, 1, tid, -1, SQLITE_TRANSIENT);
  if (sqlite3_step(st) == SQLITE_ROW) snprintf(tab, n, "%s", sqlite3_column_text(st, 0));
  sqlite3_finalize(st);
}

/* The folder's current name and the finished picture (written by write_tile)
 * into the home screen database. 0 on success; -1 with h->err if it can't. */
static int refresh_in_place(hh_t *h, const char *tid) {
  char name[FOLDER_NAME_MAX * 2] = "", path[520];
  sqlite3_stmt *st = prep(h, "SELECT name FROM hh.folders WHERE title_id=?1");
  if (!st) return -1;
  sqlite3_bind_text(st, 1, tid, -1, SQLITE_TRANSIENT);
  if (sqlite3_step(st) == SQLITE_ROW) snprintf(name, sizeof(name), "%s", sqlite3_column_text(st, 0));
  sqlite3_finalize(st);
  snprintf(path, sizeof(path), "%s/%s/sce_sys/icon0.png", F.app_dir, tid);
  unsigned char *png = NULL;
  size_t png_len = 0;
  if (read_file(path, &png, &png_len)) {
    ferr(h, "Couldn't read the folder's picture back.%s", "");
    return -1;
  }
  int rc = custom_refresh_folder_tile(h, tid, name, png, png_len);
  free(png);
  return rc;
}

/* Brings the folder's tile up to date after a change. A tile that is already
 * in the home screen database is updated there directly (seconds); a new tile,
 * or one that can't be updated that way, goes through the console's installer
 * (about 90 seconds on newer firmware). */
static int update_tile(hh_t *h, const char *tid, char *note, size_t notesz) {
  if (tile_present(h, tid)) {
    long t0 = now_ms();
    if (write_tile(h, tid) == 0) {
      hh_log("folder %s: tile files written to %s/%s", tid, F.app_dir, tid);
      if (refresh_in_place(h, tid) == 0) {
        char tab[16];
        folder_tab(h, tid, tab, sizeof(tab));
        int moved = place_tile(h, tid, tab);
        hh_log("folder %s: updated without the installer in %ld ms (placed on %s tab, changed=%d)", tid,
               now_ms() - t0, tab, moved);
        return 0;
      }
      hh_log("folder %s: couldn't update it in the database (%s), using the installer", tid, h->err);
    } else {
      hh_log("folder %s: writing tile files failed: %s", tid, h->err);
      return -1;
    }
  }
  return install_tile(h, tid, note, notesz);
}

/* ---- the folder cover drawn again (random games, or a game on it is gone) ----
 * Only for folders with the automatic picture and a tile in the home screen database: the picture is drawn again and
 * put into the database directly, never through the installer. The console shows it when the home screen redraws. */
static pthread_mutex_t g_cover_mx = PTHREAD_MUTEX_INITIALIZER;

static int cover_redraw(hh_t *h, const char *tid, const char *why) {
  if (count1(h, "SELECT custom_icon FROM hh.folders WHERE title_id=?1", tid) > 0) return 1; /* the user's own picture */
  if (!tile_present(h, tid)) return 1; /* not installed yet: the install draws it */
  long t0 = now_ms();
  if (write_tile(h, tid) || refresh_in_place(h, tid)) {
    hh_log("folder %s: the cover couldn't be drawn again (%s)", tid, h->err);
    return -1;
  }
  int r, e;
  long long l;
  char cover[ICON_COLLAGE_MAX * 16 + 16];
  cover_read(h, tid, &r, &e, &l, cover, sizeof(cover), NULL, 0);
  hh_log("folder %s: cover drawn again (%s): %s (%ld ms)", tid, why, cover[0] ? cover : "no games", now_ms() - t0);
  return 0;
}

int folders_cover_set(hh_t *h, const char *tid, int on, int rcolor, int rstyle, int every, int *changed) {
  int random, ev, rc, rs, cs;
  long long last;
  char cc[16];
  *changed = 0;
  if (!tid || !tid[0]) return -1;
  if (every < 0) every = 0;
  cover_read(h, tid, &random, &ev, &last, NULL, 0, NULL, 0);
  cover_extra(h, tid, &rc, &rs, cc, sizeof(cc), &cs);
  on = on ? 1 : 0;
  rcolor = rcolor ? 1 : 0;
  rstyle = rstyle ? 1 : 0;
  if (random == on && rc == rcolor && rs == rstyle && ev == every) return 0;
  char v[24];
  if (random != on || rc != rcolor || rs != rstyle) { /* the timer starts again from now */
    snprintf(v, sizeof(v), "%lld", (long long)time(NULL));
    cover_store(h, tid, "last", v);
  }
  if (random != on) cover_store(h, tid, "cover", ""); /* the next drawing picks again (or goes back to the folder's order) */
  if (rc != rcolor) cover_store(h, tid, "cur_color", ""); /* picked at the next drawing; off: the folder's own colour */
  if (rs != rstyle) run1(h, "UPDATE hh.folder_cover SET cur_style=NULL WHERE title_id=?1", tid, NULL);
  snprintf(v, sizeof(v), "%d", on);
  cover_store(h, tid, "random", v);
  snprintf(v, sizeof(v), "%d", rcolor);
  cover_store(h, tid, "rcolor", v);
  snprintf(v, sizeof(v), "%d", rstyle);
  cover_store(h, tid, "rstyle", v);
  snprintf(v, sizeof(v), "%d", every);
  cover_store(h, tid, "every", v);
  *changed = 1;
  char tm[32] = "";
  if ((on || rcolor || rstyle) && every) snprintf(tm, sizeof(tm), ", at most every %d min", every);
  hh_log("folder %s: random on the cover: games %s, colour %s, layout %s%s", tid, on ? "on" : "off", rcolor ? "on" : "off",
         rstyle ? "on" : "off", tm);
  return 0;
}

int folders_cover_redraw(hh_t *h, const char *tid) {
  pthread_mutex_lock(&g_cover_mx);
  int rc = cover_redraw(h, tid, "the setting changed");
  pthread_mutex_unlock(&g_cover_mx);
  return rc;
}

/* why: 0 HSM start (only: a game on a cover is gone), 1 this folder was opened, 2 a game started (every folder) */
void folders_cover_event(hh_t *h, const char *tid, int why, int unit_s) {
  if (g_busy > 0 || pthread_mutex_trylock(&g_cover_mx) != 0) return; /* a folder is being saved, or this runs already */
  char (*ids)[16] = malloc(FOLDER_MAX * sizeof(*ids));
  if (!ids) {
    pthread_mutex_unlock(&g_cover_mx);
    return;
  }
  int n = 0;
  if (tid && tid[0]) snprintf(ids[n++], 16, "%s", tid);
  else n = folders_ids(h, ids, FOLDER_MAX);
  time_t now = time(NULL);
  for (int i = 0; i < n; i++) {
    if (count1(h, "SELECT count(*) FROM hh.folders WHERE title_id=?1 AND custom_icon=0", ids[i]) <= 0) continue;
    int random, every, rc, rs, cs;
    long long last;
    char cover[ICON_COLLAGE_MAX * 16 + 16], cc[16];
    cover_read(h, ids[i], &random, &every, &last, cover, sizeof(cover), NULL, 0);
    cover_extra(h, ids[i], &rc, &rs, cc, sizeof(cc), &cs);
    /* is a game on the cover gone? (a folder drawn before the cover was kept: its first games) */
    int gone = 0;
    if (cover[0]) {
      for (char *p = cover; p && *p && !gone;) {
        char *c = strchr(p, ',');
        if (c) *c = '\0';
        gone = !game_installed(h, p) || !is_member(h, p, ids[i]);
        p = c ? c + 1 : NULL;
      }
    } else {
      int slots = cover_slots(rs && cs >= 0 ? cs : (int)count1(h, "SELECT style FROM hh.folders WHERE title_id=?1", ids[i]));
      sqlite3_stmt *st = prep(h, "SELECT title_id FROM hh.folder_items WHERE folder=?1 ORDER BY pos");
      if (st) {
        sqlite3_bind_text(st, 1, ids[i], -1, SQLITE_TRANSIENT);
        for (int k = 0; !gone && k < slots && sqlite3_step(st) == SQLITE_ROW; k++) {
          const char *it = (const char *)sqlite3_column_text(st, 0);
          if (it && !game_installed(h, it)) gone = 1;
        }
        sqlite3_finalize(st);
      }
    }
    int due = why != 0 && (random || rc || rs) && (every <= 0 || (long long)now - last >= (long long)every * (unit_s > 0 ? unit_s : 60));
    /* one open of a folder sends two page requests (the browser and the console's own preview): draw it once */
    static char open_id[16];
    static long long open_t;
    if (due && why == 1) {
      if (!strcmp(open_id, ids[i]) && (long long)now - open_t >= 0 && (long long)now - open_t < 3) due = 0;
      else { snprintf(open_id, sizeof(open_id), "%s", ids[i]); open_t = (long long)now; }
    }
    if (due) {
      char v[24];
      snprintf(v, sizeof(v), "%lld", (long long)now);
      if (random) cover_store(h, ids[i], "cover", "");
      if (rc) cover_new_color(h, ids[i]);
      if (rs) cover_new_style(h, ids[i]);
      cover_store(h, ids[i], "last", v);
    }
    if (gone || due)
      cover_redraw(h, ids[i], due ? (why == 1 ? "random cover, the folder was opened" : "random cover, a game started")
                                  : "a game on it is no longer installed");
  }
  free(ids);
  pthread_mutex_unlock(&g_cover_mx);
}

/* ------------------------------------------------------------------------- */
/* JSON                                                                      */
/* ------------------------------------------------------------------------- */

/* ---- The folder page's own settings, per folder (hh.folder_page): the sort, the view, the tiles per row and the
 * columns of the compact and list views, the highlight colour. Empty / 0 = the default folder settings. */
static const char *PAGE_SORTS[] = {"name_asc", "name_desc", "recent_desc", "recent_asc", "installed_desc", "installed_asc", "custom"};

int folders_page_valid(const char *key, const char *val) {
  if (!key || !val) return 0;
  if (!val[0]) return !strcmp(key, "sort") || !strcmp(key, "view") || !strcmp(key, "perrow") || !strcmp(key, "cols_compact") ||
                      !strcmp(key, "cols_list") || !strcmp(key, "hl") || !strcmp(key, "tint") || !strcmp(key, "tint_rand");
  if (!strcmp(key, "sort")) {
    for (size_t i = 0; i < sizeof(PAGE_SORTS) / sizeof(PAGE_SORTS[0]); i++)
      if (!strcmp(val, PAGE_SORTS[i])) return 1;
    return 0;
  }
  if (!strcmp(key, "view")) return !strcmp(val, "grid") || !strcmp(val, "compact") || !strcmp(val, "list");
  int n = atoi(val);
  if (!strcmp(key, "perrow")) return n >= 5 && n <= 10;
  if (!strcmp(key, "cols_compact") || !strcmp(key, "cols_list")) return n >= 1 && n <= 3;
  if (!strcmp(key, "hl")) return strlen(val) < 16; /* the colour names are checked by the caller */
  if (!strcmp(key, "tint") || !strcmp(key, "tint_rand")) return !strcmp(val, "1"); /* the folder's (random) colour inside it */
  return 0;
}

int folders_page_set(hh_t *h, const char *tid, const char *key, const char *val) {
  if (!folders_is_folder(tid) || count1(h, "SELECT count(*) FROM hh.folders WHERE title_id=?1", tid) == 0) {
    ferr(h, "%s", "No such folder.");
    return -1;
  }
  if (!folders_page_valid(key, val)) {
    ferr(h, "%s", "Unknown folder page setting.");
    return -1;
  }
  char sql[200];
  int num = !strcmp(key, "perrow") || !strcmp(key, "cols_compact") || !strcmp(key, "cols_list") || !strcmp(key, "tint") || !strcmp(key, "tint_rand");
  run1(h, "INSERT OR IGNORE INTO hh.folder_page(title_id) VALUES(?1)", tid, NULL);
  snprintf(sql, sizeof(sql), "UPDATE hh.folder_page SET %s=%s WHERE title_id=?1", key, num ? "CAST(?2 AS INTEGER)" : "?2");
  return run1(h, sql, tid, num && !val[0] ? "0" : val);
}

void folders_page_json(hh_t *h, const char *tid, strbuf_t *sb) {
  sqlite3_stmt *st = prep(h, "SELECT sort, view, perrow, cols_compact, cols_list, hl, tint, tint_rand FROM hh.folder_page WHERE title_id=?1");
  int found = 0;
  if (st) {
    sqlite3_bind_text(st, 1, tid, -1, SQLITE_TRANSIENT);
    if (sqlite3_step(st) == SQLITE_ROW) {
      found = 1;
      sb_puts(sb, "{\"sort\":");
      sb_json_str(sb, (const char *)sqlite3_column_text(st, 0));
      sb_puts(sb, ",\"view\":");
      sb_json_str(sb, (const char *)sqlite3_column_text(st, 1));
      sb_printf(sb, ",\"perrow\":%d,\"cols_compact\":%d,\"cols_list\":%d,\"hl\":", sqlite3_column_int(st, 2), sqlite3_column_int(st, 3),
                sqlite3_column_int(st, 4));
      sb_json_str(sb, (const char *)sqlite3_column_text(st, 5));
      sb_printf(sb, ",\"tint\":%d,\"tint_rand\":%d}", sqlite3_column_int(st, 6), sqlite3_column_int(st, 7));
    }
    sqlite3_finalize(st);
  }
  if (!found) sb_puts(sb, "{\"sort\":\"\",\"view\":\"\",\"perrow\":0,\"cols_compact\":0,\"cols_list\":0,\"hl\":\"\",\"tint\":0,\"tint_rand\":0}");
}

/* When a game was installed (seconds since 1970, 0 when unknown): the creation time of its folder in the apps folder
 * (the console keeps no install date in app.db that we know of), the modification time where there is none. As in
 * xyzroe's pull request #18. */
static long long install_time(const char *tid) {
  if (!hh_valid_tid(tid)) return 0;
  char p[400];
  snprintf(p, sizeof(p), "%s/%s", F.app_dir, tid);
  struct stat st;
  if (stat(p, &st)) return 0;
#if defined(__FreeBSD__) || defined(__APPLE__) /* the PS5 */
  if (st.st_birthtime > 0) return (long long)st.st_birthtime;
#endif
  return (long long)st.st_mtime;
}

static void folder_json(hh_t *h, const char *tid, strbuf_t *sb) {
  sqlite3_stmt *st = prep(h, "SELECT name, tab, color, custom_icon, style FROM hh.folders WHERE title_id=?1");
  if (!st) return;
  sqlite3_bind_text(st, 1, tid, -1, SQLITE_TRANSIENT);
  if (sqlite3_step(st) != SQLITE_ROW) {
    sqlite3_finalize(st);
    return;
  }
  sb_printf(sb, "{\"id\":\"%s\",\"name\":", tid);
  sb_json_str(sb, (const char *)sqlite3_column_text(st, 0));
  sb_puts(sb, ",\"tab\":");
  sb_json_str(sb, (const char *)sqlite3_column_text(st, 1));
  sb_puts(sb, ",\"color\":");
  sb_json_str(sb, (const char *)sqlite3_column_text(st, 2));
  sb_printf(sb, ",\"custom_icon\":%s,\"style\":%d", sqlite3_column_int(st, 3) ? "true" : "false", sqlite3_column_int(st, 4));
  sqlite3_finalize(st);
  {
    int crand, cev, crc, crs, ccs;
    long long clast;
    char ccc[16];
    cover_read(h, tid, &crand, &cev, &clast, NULL, 0, NULL, 0);
    cover_extra(h, tid, &crc, &crs, ccc, sizeof(ccc), &ccs);
    sb_printf(sb, ",\"cover_random\":%s,\"cover_color\":%s,\"cover_style\":%s,\"cover_every\":%d", crand ? "true" : "false",
              crc ? "true" : "false", crs ? "true" : "false", cev);
    sb_puts(sb, ",\"cover_cur_color\":"); /* the colour the cover has now (Random colour) */
    sb_json_str(sb, crc ? ccc : "");
  }
  char bgp[400];
  sb_printf(sb, ",\"custom_bg\":%s", folders_bg_path(tid, bgp, sizeof(bgp)) == 0 ? "true" : "false");
  char fname[200];
  long long frecent = 0;
  title_info(h, tid, fname, sizeof(fname), &frecent); /* the folder tile's home-screen order */
  sb_printf(sb, ",\"recent\":%lld", frecent);
  sb_puts(sb, ",\"page_own\":");
  folders_page_json(h, tid, sb);
  sb_printf(sb, ",\"installed\":%s,\"notreg\":%s,\"items\":[", tile_present(h, tid) ? "true" : "false", folders_gave_up(tid) ? "true" : "false");

  st = prep(h, "SELECT title_id FROM hh.folder_items WHERE folder=?1 ORDER BY pos");
  int first = 1;
  if (st) {
    sqlite3_bind_text(st, 1, tid, -1, SQLITE_TRANSIENT);
    while (sqlite3_step(st) == SQLITE_ROW) {
      const char *it = (const char *)sqlite3_column_text(st, 0);
      char name[200];
      long long recent;
      title_info(h, it, name, sizeof(name), &recent);
      sb_printf(sb, "%s{\"id\":\"%s\",\"name\":", first ? "" : ",", it);
      sb_json_str(sb, name);
      sb_printf(sb, ",\"recent\":%lld,\"installed_at\":%lld}", recent, install_time(it));
      first = 0;
    }
    sqlite3_finalize(st);
  }
  sb_puts(sb, "]}");
}

/* Title ids of all folders Home Screen Manager made. Returns how many were put in ids. */
int folders_ids(hh_t *h, char (*ids)[16], int max) {
  sqlite3_stmt *st = prep(h, "SELECT title_id FROM hh.folders ORDER BY created_at, title_id");
  int n = 0;
  while (st && n < max && sqlite3_step(st) == SQLITE_ROW) {
    const char *v = (const char *)sqlite3_column_text(st, 0);
    if (v) snprintf(ids[n++], 16, "%.15s", v);
  }
  if (st) sqlite3_finalize(st);
  return n;
}

int folders_list_json(hh_t *h, strbuf_t *sb) {
  sqlite3_stmt *st = prep(h, "SELECT title_id FROM hh.folders ORDER BY created_at, title_id");
  if (!st) return -1;
  char ids[FOLDER_MAX][16];
  int n = 0;
  while (sqlite3_step(st) == SQLITE_ROW && n < FOLDER_MAX)
    snprintf(ids[n++], 16, "%s", (const char *)sqlite3_column_text(st, 0));
  sqlite3_finalize(st);
  sb_puts(sb, "[");
  for (int i = 0; i < n; i++) {
    if (i) sb_puts(sb, ",");
    folder_json(h, ids[i], sb);
  }
  sb_puts(sb, "]");
  return 0;
}

int folders_get_json(hh_t *h, const char *tid, strbuf_t *sb) {
  if (!folders_is_folder(tid) ||
      count1(h, "SELECT count(*) FROM hh.folders WHERE title_id=?1", tid) == 0) {
    ferr(h, "That folder doesn't exist.%s", "");
    return -1;
  }
  folder_json(h, tid, sb);
  return 0;
}

int folders_of_title(hh_t *h, const char *tid, char *out, size_t outsz) {
  out[0] = '\0';
  sqlite3_stmt *st = prep(h, "SELECT folder FROM hh.folder_items WHERE title_id=?1 ORDER BY folder LIMIT 1");
  if (!st) return -1;
  sqlite3_bind_text(st, 1, tid, -1, SQLITE_TRANSIENT);
  if (sqlite3_step(st) == SQLITE_ROW) snprintf(out, outsz, "%.15s", sqlite3_column_text(st, 0));
  sqlite3_finalize(st);
  return 0;
}

/* ------------------------------------------------------------------------- */
/* save / delete                                                             */
/* ------------------------------------------------------------------------- */

static int clean_name(const char *in, char *out, size_t outsz) {
  while (*in == ' ') in++;
  size_t n = 0;
  for (const unsigned char *p = (const unsigned char *)in; *p && n + 1 < outsz; p++) {
    if (*p < 0x20 || *p == 0x7f) continue;
    out[n++] = (char)*p;
  }
  while (n && out[n - 1] == ' ') n--;
  /* never cut a UTF-8 sequence in half */
  while (n && ((unsigned char)out[n - 1] & 0xC0) == 0x80 && n == outsz - 1) n--;
  out[n] = '\0';
  return n > 0 && n <= FOLDER_NAME_MAX ? 0 : -1;
}

/* 1 if the folder already has exactly this name, tab, colour and look (and its tile is in the home screen
 * database): a save that only changes the games needs nothing done to the tile. */
static int folder_same_look_c(hh_t *h, const char *tid, const char *name, const char *tab, const char *color, int style, int ignore_color) {
  if (!tile_present(h, tid)) return 0;
  sqlite3_stmt *st = prep(h, "SELECT name, tab, color, style FROM hh.folders WHERE title_id=?1");
  if (!st) return 0;
  sqlite3_bind_text(st, 1, tid, -1, SQLITE_TRANSIENT);
  int same = 0;
  if (sqlite3_step(st) == SQLITE_ROW)
    same = !strcmp(name, (const char *)sqlite3_column_text(st, 0)) &&
           !strcmp(tab, (const char *)sqlite3_column_text(st, 1)) &&
           (ignore_color || !strcmp(color, (const char *)sqlite3_column_text(st, 2))) &&
           (style < 0 || style == sqlite3_column_int(st, 3));
  sqlite3_finalize(st);
  return same;
}
static int folder_same_look(hh_t *h, const char *tid, const char *name, const char *tab, const char *color, int style) {
  return folder_same_look_c(h, tid, name, tab, color, style, 0);
}

/* 1 if the folder already has exactly this name, tab, colour and games in this
 * order (and its tile is in the home screen database), so saving would do nothing. */
static int folder_unchanged(hh_t *h, const char *tid, const char *name, const char *tab, const char *color,
                            int style, char (*items)[16], int n) {
  if (!tile_present(h, tid)) return 0;
  sqlite3_stmt *st = prep(h, "SELECT name, tab, color, style FROM hh.folders WHERE title_id=?1");
  if (!st) return 0;
  sqlite3_bind_text(st, 1, tid, -1, SQLITE_TRANSIENT);
  int same = 0;
  if (sqlite3_step(st) == SQLITE_ROW)
    same = !strcmp(name, (const char *)sqlite3_column_text(st, 0)) &&
           !strcmp(tab, (const char *)sqlite3_column_text(st, 1)) &&
           !strcmp(color, (const char *)sqlite3_column_text(st, 2)) &&
           (style < 0 || style == sqlite3_column_int(st, 3));
  sqlite3_finalize(st);
  if (!same) return 0;
  st = prep(h, "SELECT title_id FROM hh.folder_items WHERE folder=?1 ORDER BY pos");
  if (!st) return 0;
  sqlite3_bind_text(st, 1, tid, -1, SQLITE_TRANSIENT);
  int i = 0;
  while (sqlite3_step(st) == SQLITE_ROW) {
    if (i >= n || strcmp(items[i], (const char *)sqlite3_column_text(st, 0))) {
      same = 0;
      break;
    }
    i++;
  }
  sqlite3_finalize(st);
  return same && i == n;
}

int folders_has_tile(hh_t *h, const char *tid) { return tile_present(h, tid); }

/* register the tile again with the one-tile install; the console may redraw it by itself */
int folders_soft_install(hh_t *h, const char *tid) {
  g_soft_ok = 0;
  if (!tile_present(h, tid)) return 0;
  long t_soft = now_ms();
  char dummy[200] = "";
  int src = install_tile(h, tid, dummy, sizeof(dummy));
  hh_log("folder %s: soft redraw: the tile was installed again in %ld ms (%s)", tid, now_ms() - t_soft,
         src == 0 ? "ok, no home screen restart is asked for" : "it failed, the home screen is restarted as usual");
  g_soft_ok = src == 0;
  return g_soft_ok;
}

static int folders_save_impl(hh_t *h, const char *tid_in, const char *name_in, const char *tab,
                             const char *color, int style, const char *items_csv, char *out_tid,
                             char *note, size_t notesz, int *changed) {
  long t_start = now_ms();
  if (changed) *changed = 1;
  if (note) note[0] = '\0';
  hh_log("folder save: id='%s' tab=%s color=%s items='%.200s'", tid_in ? tid_in : "", tab ? tab : "",
         color ? color : "", items_csv ? items_csv : "");
  if (h->nusers == 0) {
    ferr(h, "The home screen database layout isn't supported.%s", "");
    return -1;
  }
  char name[FOLDER_NAME_MAX + 8];
  if (!name_in || clean_name(name_in, name, sizeof(name))) {
    ferr(h, "Give the folder a name (up to %s characters).", "48");
    return -1;
  }
  if (!tab || (strcmp(tab, "games") && strcmp(tab, "media"))) tab = "games";
  char keep_tab[16] = "";
  if (tid_in && tid_in[0] && folders_is_folder(tid_in)) { /* a folder stays in the tab it was made in */
    sqlite3_stmt *ts = prep(h, "SELECT tab FROM hh.folders WHERE title_id=?1");
    if (ts) {
      sqlite3_bind_text(ts, 1, tid_in, -1, SQLITE_TRANSIENT);
      if (sqlite3_step(ts) == SQLITE_ROW && sqlite3_column_text(ts, 0)) snprintf(keep_tab, sizeof(keep_tab), "%s", sqlite3_column_text(ts, 0));
      sqlite3_finalize(ts);
    }
    if (keep_tab[0] && strcmp(keep_tab, tab)) {
      hh_log("folder %s: a move to the %s tab was asked for and left out: a folder stays in the tab it was created in (%s)", tid_in, tab, keep_tab);
      tab = keep_tab;
    }
  }
  if (!icon_valid_color(color)) color = "blue";
  if (style >= ICON_STYLES || style < -1) style = 0;

  /* parse and check the games */
  char (*items)[16] = calloc(FOLDER_ITEMS_MAX, 16);
  if (!items) return -1;
  int n = 0;
  const char *p = items_csv ? items_csv : "";
  while (*p && n < FOLDER_ITEMS_MAX) {
    size_t len = strcspn(p, ",");
    char t[32];
    if (len > 0 && len < sizeof(t)) {
      memcpy(t, p, len);
      t[len] = '\0';
      int dup = 0;
      for (int i = 0; i < n; i++) dup |= !strcmp(items[i], t);
      if (!dup && hh_valid_tid(t) && !folders_is_folder(t) && !hh_is_locked(t) && !hh_is_internal(t))
        snprintf(items[n++], 16, "%.15s", t);
    }
    p += len;
    if (*p == ',') p++;
  }

  /* folder id */
  char tid[16] = "";
  if (tid_in && tid_in[0]) {
    if (!folders_is_folder(tid_in) ||
        count1(h, "SELECT count(*) FROM hh.folders WHERE title_id=?1", tid_in) == 0) {
      free(items);
      ferr(h, "That folder doesn't exist.%s", "");
      return -1;
    }
    snprintf(tid, sizeof(tid), "%s", tid_in);
  } else {
    /* a number that was never used: above the highest one used so far */
    const char *src = "";
    int from = highest_folder_number(h, &src) + 1;
    for (int i = from; i <= 99999 && !tid[0]; i++) {
      char cand[16];
      snprintf(cand, sizeof(cand), FOLDER_PREFIX "%05d", i);
      if (count1(h, "SELECT count(*) FROM hh.folders WHERE title_id=?1", cand) == 0 && !tile_present(h, cand)) snprintf(tid, sizeof(tid), "%s", cand);
    }
    if (!tid[0]) {
      free(items);
      ferr(h, "Home Screen Manager has used up all folder numbers (up to %s), so no new folder can be made.", FOLDER_PREFIX "99999");
      return -1;
    }
    if (count1(h, "SELECT count(*) FROM hh.folders", NULL) >= FOLDER_MAX) {
      free(items);
      ferr(h, "You already have the maximum of %s folders.", "99");
      return -1;
    }
    note_last_number(atoi(tid + 4));
    hh_log("folder %s: a number that was never used (the highest one so far was %d, in %s)", tid, from - 1, src);
  }

  /* an existing folder that is already exactly like this: nothing to do */
  if (tid_in && tid_in[0] && folder_unchanged(h, tid, name, tab, color, style, items, n)) {
    hh_log("folder %s: nothing changed, nothing done", tid);
    if (changed) *changed = 0;
    snprintf(out_tid, 16, "%s", tid);
    free(items);
    return 0;
  }

  /* only the games change: the folder tile on the home screen looks the same afterwards, so it is left alone (an install
   * made the console bring back the hidden games and move a tile) */
  int games_only = tid_in && tid_in[0] && folder_same_look(h, tid, name, tab, color, style);
  /* only the colour (and maybe the games) change: the console's pass after the install of a colour change only moved the
   * picture path, which is written here as well, so the install is left out */
  int colour_only = !games_only && tid_in && tid_in[0] && folder_same_look_c(h, tid, name, tab, color, style, 1);

  /* 1. records (one transaction) */
  char (*removed)[16] = calloc(FOLDER_ITEMS_MAX, 16);
  int *removed_hidden = calloc(FOLDER_ITEMS_MAX, sizeof(int));
  int nrem = 0;
  if (!removed || !removed_hidden) goto oom;
  if (run1(h, "BEGIN IMMEDIATE", NULL, NULL)) goto fail;
  {
    sqlite3_stmt *st = prep(h,
        "INSERT INTO hh.folders(title_id, name, tab, color, custom_icon, created_at, style) "
        "VALUES(?1, ?2, ?3, ?4, 0, datetime('now'), MAX(?5, 0)) ON CONFLICT(title_id) DO UPDATE SET "
        "name=excluded.name, tab=excluded.tab, color=excluded.color, style=CASE WHEN ?5 < 0 THEN style ELSE ?5 END");
    if (!st) goto rollback;
    sqlite3_bind_text(st, 1, tid, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 3, tab, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 4, color, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(st, 5, style);
    int rc = sqlite3_step(st);
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE) {
      ferr(h, "Database error: %s", sqlite3_errmsg(h->db));
      goto rollback;
    }

    /* games that left this folder */
    st = prep(h, "SELECT title_id, was_hidden FROM hh.folder_items WHERE folder=?1");
    if (!st) goto rollback;
    sqlite3_bind_text(st, 1, tid, -1, SQLITE_TRANSIENT);
    while (sqlite3_step(st) == SQLITE_ROW && nrem < FOLDER_ITEMS_MAX) {
      const char *it = (const char *)sqlite3_column_text(st, 0);
      int keep = 0;
      for (int i = 0; i < n && !keep; i++) keep = !strcmp(items[i], it);
      if (keep) continue;
      snprintf(removed[nrem], 16, "%s", it);
      removed_hidden[nrem++] = sqlite3_column_int(st, 1);
    }
    sqlite3_finalize(st);
    /* leaving this folder only: the game's rows in other folders stay */
    for (int i = 0; i < nrem; i++) {
      st = prep(h, "DELETE FROM hh.folder_items WHERE title_id=?1 AND folder=?2");
      if (!st) goto rollback;
      sqlite3_bind_text(st, 1, removed[i], -1, SQLITE_TRANSIENT);
      sqlite3_bind_text(st, 2, tid, -1, SQLITE_TRANSIENT);
      rc = sqlite3_step(st);
      sqlite3_finalize(st);
      if (rc != SQLITE_DONE) {
        ferr(h, "Database error: %s", sqlite3_errmsg(h->db));
        goto rollback;
      }
    }

    /* games in the folder now, in order. A game already in another folder
     * keeps that folder's was_hidden: it was hidden by the folder, not by the
     * user, so the hide list can't be used to work it out a second time. */
    for (int i = 0; i < n; i++) {
      st = prep(h,
          "INSERT INTO hh.folder_items(title_id, folder, pos, was_hidden) VALUES(?1, ?2, ?3, "
          " COALESCE((SELECT was_hidden FROM hh.folder_items WHERE title_id=?1 LIMIT 1),"
          "           (SELECT count(*) FROM hh.wanted WHERE title_id=?1))) "
          "ON CONFLICT(title_id, folder) DO UPDATE SET pos=excluded.pos");
      if (!st) goto rollback;
      sqlite3_bind_text(st, 1, items[i], -1, SQLITE_TRANSIENT);
      sqlite3_bind_text(st, 2, tid, -1, SQLITE_TRANSIENT);
      sqlite3_bind_int(st, 3, i);
      rc = sqlite3_step(st);
      sqlite3_finalize(st);
      if (rc != SQLITE_DONE) {
        ferr(h, "Database error: %s", sqlite3_errmsg(h->db));
        goto rollback;
      }
    }
  }
  if (run1(h, "COMMIT", NULL, NULL)) goto rollback;

  /* 2. hide the games inside, show the ones that left */
  int missing = 0;
  for (int i = 0; i < n; i++)
    if (hh_hide(h, items[i])) missing++;
  for (int i = 0; i < nrem; i++)
    if (!removed_hidden[i] &&
        count1(h, "SELECT count(*) FROM hh.folder_items WHERE title_id=?1", removed[i]) == 0)
      hh_unhide(h, removed[i]); /* left its last folder */

  /* 3. the tile itself */
  g_soft_ok = 0;
  int rc = 0;
  if (games_only) {
    hh_log("folder %s: only the games changed, the tile is left alone (no install)", tid);
    g_soft_ok = 1; /* nothing on the home screen needs a restart */
  } else {
    rc = update_tile(h, tid, note, notesz);
    if (rc) goto fail;
  }
  if (colour_only) {
    hh_log("folder %s: only the colour changed, the tile files and the picture entries are written, no install", tid);
    g_soft_ok = 1;
  } else if (!games_only && !t_defer && tid_in && tid_in[0]) folders_soft_install(h, tid);
  else if (!games_only && !t_defer && tile_present(h, tid)) g_soft_ok = 1; /* a new folder: the install above put its tile on the home screen, no restart is needed */
  hh_log("folder %s: saved, %d game(s), %d hide failure(s), %d removed (%ld ms in all)", tid, n, missing, nrem,
         now_ms() - t_start);
  if (missing && note && !note[0])
    snprintf(note, notesz, "%d game(s) couldn't be hidden from the home screen.", missing);

  snprintf(out_tid, 16, "%s", tid);
  free(items);
  free(removed);
  free(removed_hidden);
  return 0;

rollback:
  run1(h, "ROLLBACK", NULL, NULL);
  goto fail;
oom:
  ferr(h, "Out of memory.%s", "");
fail:
  hh_log("folder save failed: %s", h->err);
  free(items);
  free(removed);
  free(removed_hidden);
  return -1;
}

int folders_save(hh_t *h, const char *tid_in, const char *name_in, const char *tab, const char *color, int style,
                 const char *items_csv, char *out_tid, char *note, size_t notesz, int *changed) {
  __sync_fetch_and_add(&g_busy, 1);
  int rc = folders_save_impl(h, tid_in, name_in, tab, color, style, items_csv, out_tid, note, notesz, changed);
  __sync_fetch_and_sub(&g_busy, 1);
  return rc;
}

static char g_meta_dir[256];
void folders_set_appmeta_dir(const char *d) { snprintf(g_meta_dir, sizeof(g_meta_dir), "%s", d ? d : ""); }
static void rm_tree(const char *path, int depth);
/* the console keeps a copy of a tile's data under appmeta too; it can bring the tile back later */
static void remove_meta_dir(const char *tid) {
  if (!g_meta_dir[0] || !folders_is_folder(tid)) return;
  char p[600];
  snprintf(p, sizeof(p), "%s/%s", g_meta_dir, tid);
  rm_tree(p, 0);
}

static void remove_tile_files(const char *tid) {
  char p[500];
  snprintf(p, sizeof(p), "%s/%s/sce_sys/param.json", F.app_dir, tid);
  unlink(p);
  snprintf(p, sizeof(p), "%s/%s/sce_sys/icon0.png", F.app_dir, tid);
  unlink(p);
  snprintf(p, sizeof(p), "%s/%s/sce_sys/pic0.dds", F.app_dir, tid);
  unlink(p);
  snprintf(p, sizeof(p), "%s/%s/sce_sys", F.app_dir, tid);
  rmdir(p);
  snprintf(p, sizeof(p), "%s/%s", F.app_dir, tid);
  rmdir(p);
}

int folders_set_tab(hh_t *h, const char *tid, const char *tab) {
  if (!folders_is_folder(tid) ||
      count1(h, "SELECT count(*) FROM hh.folders WHERE title_id=?1", tid) == 0) {
    ferr(h, "That folder doesn't exist.%s", "");
    return -1;
  }
  if (!tab || (strcmp(tab, "games") && strcmp(tab, "media"))) {
    ferr(h, "Choose the Games or Media tab.%s", "");
    return -1;
  }
  /* a folder stays in the tab it was created in (a move could leave the old tile on screen) */
  {
    char cur[16] = "";
    sqlite3_stmt *ts = prep(h, "SELECT tab FROM hh.folders WHERE title_id=?1");
    if (ts) {
      sqlite3_bind_text(ts, 1, tid, -1, SQLITE_TRANSIENT);
      if (sqlite3_step(ts) == SQLITE_ROW && sqlite3_column_text(ts, 0)) snprintf(cur, sizeof(cur), "%s", sqlite3_column_text(ts, 0));
      sqlite3_finalize(ts);
    }
    if (strcmp(cur, tab)) {
      hh_log("folder %s: a move to the %s tab was refused, a folder stays in the tab it was created in", tid, tab);
      ferr(h, "A folder stays in the tab it was created in. Make a new folder in the other tab instead.%s", "");
      return -1;
    }
  }
  place_tile(h, tid, tab);
  return 0;
}

/* Takes one app out of a folder. It goes back on its tab once it is out of its
 * last folder. folder may be NULL/"" when the app is in only one. */
int folders_remove_member(hh_t *h, const char *tid, const char *folder_in) {
  char folder[16] = "";
  if (folders_of_title(h, tid, folder, sizeof(folder)) || !folder[0]) {
    ferr(h, "That app isn't in a folder.%s", "");
    return -1;
  }
  if (folder_in && folder_in[0]) {
    if (!folders_is_folder(folder_in) || !is_member(h, tid, folder_in)) {
      ferr(h, "That app isn't in that folder.%s", "");
      return -1;
    }
    snprintf(folder, sizeof(folder), "%.15s", folder_in);
  } else if (count1(h, "SELECT count(*) FROM hh.folder_items WHERE title_id=?1", tid) > 1) {
    ferr(h, "This app is in more than one folder. Choose which folder to take it out of.%s", "");
    return -1;
  }
  /* the remaining members, keeping their order */
  char (*keep)[16] = calloc(FOLDER_ITEMS_MAX, 16);
  if (!keep) return -1;
  int n = 0;
  sqlite3_stmt *st = prep(h, "SELECT title_id FROM hh.folder_items WHERE folder=?1 AND title_id<>?2 ORDER BY pos");
  if (st) {
    sqlite3_bind_text(st, 1, folder, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, tid, -1, SQLITE_TRANSIENT);
    while (sqlite3_step(st) == SQLITE_ROW && n < FOLDER_ITEMS_MAX)
      snprintf(keep[n++], 16, "%s", sqlite3_column_text(st, 0));
    sqlite3_finalize(st);
  }
  int rc;
  if (n == 0) {
    rc = folders_delete(h, folder); /* last one out: the folder goes too */
  } else {
    char name[FOLDER_NAME_MAX * 4 + 8] = "", tab[8] = "games", color[16] = "blue";
    sqlite3_stmt *f = prep(h, "SELECT name, tab, color FROM hh.folders WHERE title_id=?1");
    if (f) {
      sqlite3_bind_text(f, 1, folder, -1, SQLITE_TRANSIENT);
      if (sqlite3_step(f) == SQLITE_ROW) {
        snprintf(name, sizeof(name), "%s", sqlite3_column_text(f, 0));
        snprintf(tab, sizeof(tab), "%s", sqlite3_column_text(f, 1));
        snprintf(color, sizeof(color), "%s", sqlite3_column_text(f, 2));
      }
      sqlite3_finalize(f);
    }
    strbuf_t items;
    sb_init(&items);
    for (int i = 0; i < n; i++) sb_printf(&items, "%s%s", i ? "," : "", keep[i]);
    char out_id[16], note[160];
    rc = items.oom ? -1 : folders_save(h, folder, name, tab, color, -1, items.data, out_id, note, sizeof(note), NULL);
    sb_free(&items);
  }
  free(keep);
  if (rc == 0) hh_log("folder %s: took %s out", folder, tid);
  return rc;
}

int folders_delete(hh_t *h, const char *tid) {
  if (!folders_is_folder(tid) ||
      count1(h, "SELECT count(*) FROM hh.folders WHERE title_id=?1", tid) == 0) {
    ferr(h, "That folder doesn't exist.%s", "");
    return -1;
  }
  /* show the games again (unless they were hidden before joining, or are
   * still in another folder) */
  char (*show)[16] = calloc(FOLDER_ITEMS_MAX, 16);
  int n = 0;
  if (!show) return -1;
  sqlite3_stmt *st = prep(h, "SELECT title_id FROM hh.folder_items WHERE folder=?1 AND was_hidden=0 "
                         "AND title_id NOT IN (SELECT title_id FROM hh.folder_items WHERE folder<>?1)");
  if (st) {
    sqlite3_bind_text(st, 1, tid, -1, SQLITE_TRANSIENT);
    while (sqlite3_step(st) == SQLITE_ROW && n < FOLDER_ITEMS_MAX)
      snprintf(show[n++], 16, "%s", sqlite3_column_text(st, 0));
    sqlite3_finalize(st);
  }
  if (run1(h, "DELETE FROM hh.folder_items WHERE folder=?1", tid, NULL) ||
      run1(h, "DELETE FROM hh.folder_meta WHERE title_id=?1", tid, NULL) ||
      run1(h, "DELETE FROM hh.folder_cover WHERE title_id=?1", tid, NULL) ||
      run1(h, "DELETE FROM hh.folder_page WHERE title_id=?1", tid, NULL) ||
      run1(h, "DELETE FROM hh.folders WHERE title_id=?1", tid, NULL)) {
    free(show);
    return -1;
  }
  for (int i = 0; i < n; i++) hh_unhide(h, show[i]);
  free(show);

  int row_before = tile_present(h, tid);
  int un = plat_app_uninstall(tid);
  int row_after_un = tile_present(h, tid);
  if (un != 0) purge_tile_rows(h, tid); /* only when the console refused the uninstall */
  hh_log("folder %s: deleted (uninstall 0x%08X, %d game(s) shown)", tid, (unsigned)un, n);
  hh_log("folder %s: delete, tile in app.db: before the uninstall %s, right after it %s, after our clean-up %s", tid,
         row_before ? "yes" : "no", row_after_un ? "yes" : "no", tile_present(h, tid) ? "yes" : "no");
  note_folder_deleted(tid);
  remove_tile_files(tid);
  remove_meta_dir(tid);
  char cpath[400];
  custom_icon_path(tid, cpath, sizeof(cpath));
  unlink(cpath);
  bg_dds_path(tid, cpath, sizeof(cpath));
  unlink(cpath);
  bg_jpg_path(tid, cpath, sizeof(cpath));
  unlink(cpath);
  return 0;
}

static int folders_set_icon_impl(hh_t *h, const char *tid, const unsigned char *img, size_t len) {
  if (!folders_is_folder(tid) ||
      count1(h, "SELECT count(*) FROM hh.folders WHERE title_id=?1", tid) == 0) {
    ferr(h, "That folder doesn't exist.%s", "");
    return -1;
  }
  char cpath[400], dir[400];
  custom_icon_path(tid, cpath, sizeof(cpath));
  if (img) {
    unsigned char *png;
    size_t pl;
    if (icon_from_image(img, len, NULL, &png, &pl)) {
      ferr(h, "That picture couldn't be read. Use a PNG, JPG, BMP, GIF or TGA picture (HEIC and WebP aren't supported).%s", "");
      return -1;
    }
    snprintf(dir, sizeof(dir), "%s/folders", F.data_dir);
    mkdirs(dir);
    int rc = write_file(cpath, png, pl);
    free(png);
    if (rc) {
      ferr(h, "Couldn't save the picture.%s", "");
      return -1;
    }
  } else {
    unlink(cpath);
  }
  if (run1(h, "UPDATE hh.folders SET custom_icon=?2 WHERE title_id=?1", tid, img ? "1" : "0"))
    return -1;
  return update_tile(h, tid, NULL, 0);
}

static int folders_set_bg_impl(hh_t *h, const char *tid, const unsigned char *img, size_t len) {
  if (!folders_is_folder(tid) ||
      count1(h, "SELECT count(*) FROM hh.folders WHERE title_id=?1", tid) == 0) {
    ferr(h, "That folder doesn't exist.%s", "");
    return -1;
  }
  char dds_path[400], jpg_path[400], dir[400];
  bg_dds_path(tid, dds_path, sizeof(dds_path));
  bg_jpg_path(tid, jpg_path, sizeof(jpg_path));
  if (img) {
    /* a 4K BC7 texture, like the ones the console makes for its own apps */
    tex_fmt_t f = {TEX_DDS, TEX_BG_W, TEX_BG_H, 1, 98, 0};
    unsigned char *dds = NULL, *jpg = NULL;
    size_t dl = 0, jl = 0;
    if (tex_encode(img, len, &f, &dds, &dl)) {
      ferr(h, "That picture couldn't be read. Use a PNG, JPG, BMP, GIF or TGA picture (HEIC and WebP aren't supported).%s", "");
      return -1;
    }
    uint8_t *rgba = icon_load_cover(img, len, TEX_BG_W, TEX_BG_H);
    if (rgba) img_encode_jpg(rgba, TEX_BG_W, TEX_BG_H, 90, &jpg, &jl);
    free(rgba);
    snprintf(dir, sizeof(dir), "%s/folders", F.data_dir);
    mkdirs(dir);
    int rc = write_file(dds_path, dds, dl) || (jpg && write_file(jpg_path, jpg, jl));
    free(dds);
    free(jpg);
    if (rc) {
      ferr(h, "Couldn't save the background.%s", "");
      return -1;
    }
    hh_log("folder %s: background set (%zu bytes)", tid, dl);
    /* The tile is already registered: put the picture into its folder and point the database at it, no install. */
    if (tile_present(h, tid)) {
      char tp[420];
      snprintf(tp, sizeof(tp), "%s/%s/sce_sys/pic0.dds", F.app_dir, tid);
      char tdir[420];
      snprintf(tdir, sizeof(tdir), "%s/%s/sce_sys", F.app_dir, tid);
      mkdirs(tdir);
      unsigned char *d2 = NULL;
      size_t l2 = 0;
      if (read_file(dds_path, &d2, &l2) == 0) {
        int wr = write_file(tp, d2, l2);
        free(d2);
        if (!wr && custom_folder_bg_point(h, tid, tp) > 0) {
          hh_log("folder %s: background put on the tile without an install", tid);
          return 0;
        }
      } else free(d2);
      hh_log("folder %s: the background could not be put on the tile directly; installing", tid);
    }
  } else {
    unlink(dds_path);
    unlink(jpg_path);
    hh_log("folder %s: background removed", tid);
    /* In a bulk restore (install postponed) the tile is already registered: taking the picture away only needs
     * the tile's picture file gone and the database entry cleared. The install (about 100 s, and the home screen
     * moves games around meanwhile) is not needed for that. */
    char tile_pic[420];
    snprintf(tile_pic, sizeof(tile_pic), "%s/%s/sce_sys/pic0.dds", F.app_dir, tid);
    if (t_defer && tile_present(h, tid)) {
      unlink(tile_pic);
      custom_folder_bg_check(h, tid, 1);
      hh_log("folder %s: background taken off the tile without an install", tid);
      return 0;
    }
  }
  return install_tile(h, tid, NULL, 0);
}

int folders_set_icon(hh_t *h, const char *tid, const unsigned char *img, size_t len) {
  __sync_fetch_and_add(&g_busy, 1);
  int rc = folders_set_icon_impl(h, tid, img, len);
  __sync_fetch_and_sub(&g_busy, 1);
  return rc;
}

int folders_set_bg(hh_t *h, const char *tid, const unsigned char *img, size_t len) {
  __sync_fetch_and_add(&g_busy, 1);
  int rc = folders_set_bg_impl(h, tid, img, len);
  __sync_fetch_and_sub(&g_busy, 1);
  return rc;
}

/* The name the folder is set to have. */
static void folder_name(hh_t *h, const char *tid, char *name, size_t n) {
  name[0] = '\0';
  sqlite3_stmt *st = prep(h, "SELECT name FROM hh.folders WHERE title_id=?1");
  if (!st) return;
  sqlite3_bind_text(st, 1, tid, -1, SQLITE_TRANSIENT);
  if (sqlite3_step(st) == SQLITE_ROW) snprintf(name, n, "%s", sqlite3_column_text(st, 0));
  sqlite3_finalize(st);
}

/* Name right again on a tile that is there (0/1: something was changed). */
static int fix_tile_name(hh_t *h, const char *tid) {
  char name[FOLDER_NAME_MAX * 2];
  folder_name(h, tid, name, sizeof(name));
  /* the tile's own file keeps the name too: a database rebuild by the console would bring an old one back */
  if (name[0]) {
    char path[520], want[FOLDER_NAME_MAX * 2 + 8];
    unsigned char *old = NULL;
    size_t ol = 0;
    snprintf(path, sizeof(path), "%s/%s/sce_sys/param.json", F.app_dir, tid);
    strbuf_t q;
    sb_init(&q);
    sb_json_str(&q, name);
    snprintf(want, sizeof(want), "%s", q.data ? q.data : "");
    sb_free(&q);
    if (read_file(path, &old, &ol) == 0) {
      char *z = realloc(old, ol + 1);
      if (z) {
        old = (unsigned char *)z;
        old[ol] = 0;
        if (want[0] && !strstr((char *)old, want) && write_param(h, tid, name, path) == 0)
          hh_log("folder %s: the tile's own file had an old name, now \"%s\"", tid, name);
      }
      free(old);
    }
  }
  /* a tile file from an earlier version (or of a folder whose tab was changed) can have the wrong category: the console
   * would put the tile in the other tab whenever it registers it again, so the file is rewritten to match the tab */
  int moved = 0;
  {
    char path[520], wantcat[64];
    unsigned char *old = NULL;
    size_t ol = 0;
    snprintf(path, sizeof(path), "%s/%s/sce_sys/param.json", F.app_dir, tid);
    snprintf(wantcat, sizeof(wantcat), "\"applicationCategoryType\": %d,", param_cat(h, tid));
    if (name[0] && read_file(path, &old, &ol) == 0) {
      char *z = realloc(old, ol + 1);
      if (z) {
        old = (unsigned char *)z;
        old[ol] = 0;
        if (!strstr((char *)old, wantcat)) {
          if (write_param(h, tid, name, path) == 0) {
            hh_log("folder %s: the tile's own file now has category %d", tid, param_cat(h, tid));
            moved = 1;
          }
        } else if (param_cat(h, tid) == 67108864 && !strstr((char *)old, "\"hubAppUri\"")) {
          /* a Games tab folder made before the media hub link was in its own file: written now, so an install keeps it */
          if (write_param(h, tid, name, path) == 0) hh_log("folder %s: the tile's own file now has the media hub link", tid);
        }
      }
      free(old);
    }
  }
  /* the tile's link must point at the port we listen on now (a folder made while the menu was on another
   * port still has the old one, in its own file and in the console's databases) */
  {
    char path[520], want[220], url[160];
    unsigned char *old = NULL;
    size_t ol = 0;
    snprintf(url, sizeof(url), "http://127.0.0.1:%d/folder/%s", F.port, tid);
    snprintf(want, sizeof(want), "\"deeplinkUri\": \"%s\"", url);
    snprintf(path, sizeof(path), "%s/%s/sce_sys/param.json", F.app_dir, tid);
    if (read_file(path, &old, &ol) == 0) {
      char *z = realloc(old, ol + 1);
      if (z) {
        old = (unsigned char *)z;
        old[ol] = 0;
        if (!strstr((char *)old, want) && strstr((char *)old, "\"deeplinkUri\": \"http://127.0.0.1:") && name[0] &&
            write_param(h, tid, name, path) == 0) {
          hh_log("folder %s: the tile's own file now points at port %d", tid, F.port);
          moved = 1;
        }
      }
      free(old);
    }
    if (sysredirect_relink(h, tid, url) > 0) {
      hh_log("folder %s: the tile's link in the console's database now points at port %d", tid, F.port);
      moved = 1;
    }
  }
  return (custom_fix_folder_name(h, tid, name) > 0) | moved;
}

static int reapply_impl(hh_t *h, int *fixed, int patient, long quiet) {
  *fixed = 0;
  if (h->nusers == 0) return 0;
  if (g_busy > 0) return 0; /* a folder is being saved: its tile is on its way (see g_busy) */
  sqlite3_stmt *st = prep(h, "SELECT title_id, tab FROM hh.folders");
  if (!st) return -1;
  char ids[FOLDER_MAX][16], tabs[FOLDER_MAX][8];
  int n = 0;
  while (sqlite3_step(st) == SQLITE_ROW && n < FOLDER_MAX) {
    snprintf(ids[n], 16, "%s", sqlite3_column_text(st, 0));
    snprintf(tabs[n], 8, "%s", sqlite3_column_text(st, 1));
    n++;
  }
  sqlite3_finalize(st);
  /* A folder tile that looks missing starts the console's installer, which takes about 90 seconds and
   * puts every custom name and background through a repair. So a tile is only called missing when the
   * database answers properly, and when it is still missing a moment later. */
  char missing[FOLDER_MAX];
  int nmiss = 0;
  for (int i = 0; i < n; i++) {
    if (folders_gave_up(ids[i])) { /* two repairs didn't register it: not tried again in this run */
      missing[i] = 0;
      continue;
    }
    char p[500];
    struct stat sb;
    snprintf(p, sizeof(p), "%s/%s/sce_sys/param.json", F.app_dir, ids[i]);
    int tile = tile_present(h, ids[i]), file = stat(p, &sb) == 0;
    missing[i] = !tile || !file;
    if (missing[i]) {
      nmiss++;
      hh_log("folder repair: %s looks missing (tile in app.db: %s, param.json: %s)", ids[i], tile ? "yes" : "no", file ? "yes" : "no");
    }
  }
  /* While the watchdog runs, another tool may be re-registering games (PS4 Mount does this for every game
   * it adds, which can take minutes for many games): the console then hides the folder tiles until that is
   * done. So missing folders are only repaired when they have been missing for a while AND the home screen
   * database has been quiet for a while (nobody else is registering games any more), instead of starting a
   * 90 second install of our own in the middle of it. After a long time the repair goes ahead anyway. */
  static time_t since;
  if (patient) {
    if (!nmiss) {
      /* nothing is missing: still put every tile back on its tab (another tool's re-registering moves
       * them), which is a cheap check that only writes when a tile is off its place */
      since = 0;
      for (int i = 0; i < n; i++)
        if (place_tile(h, ids[i], tabs[i]) | fix_tile_name(h, ids[i])) (*fixed)++;
      return 0;
    }
    long wait = 45, calm = 30, most = 900;
    const char *e1 = getenv("HH_REPAIR_GRACE"), *e2 = getenv("HH_REPAIR_QUIET"), *e3 = getenv("HH_REPAIR_MAX");
    if (e1 && *e1) wait = atol(e1);
    if (e2 && *e2) calm = atol(e2);
    if (e3 && *e3) most = atol(e3);
    time_t now = time(NULL);
    if (!since) {
      since = now;
      hh_log("folder repair: waiting in case another tool is registering games (at least %ld s, and until the database is quiet for %ld s) before reinstalling %d folder(s)", wait, calm, nmiss);
    }
    long age = (long)(now - since);
    if (age < wait || (quiet < calm && age < most)) return 0;
    since = 0;
  }
  if (nmiss) {
    if (!db_answers(h)) {
      hh_log("folder repair: the database didn't answer properly, trying again later");
      return 0;
    }
    usleep(2500000);
    nmiss = 0;
    for (int i = 0; i < n; i++) {
      char p[500];
      struct stat sb;
      snprintf(p, sizeof(p), "%s/%s/sce_sys/param.json", F.app_dir, ids[i]);
      if (missing[i] && (tile_present(h, ids[i]) && stat(p, &sb) == 0)) {
        hh_log("folder repair: %s is there after all", ids[i]);
        missing[i] = 0;
      }
      nmiss += missing[i];
    }
  }
  folders_defer_install(1); /* several missing tiles need only one install */
  for (int i = 0; i < n; i++) {
    if (missing[i]) {
      if (install_tile(h, ids[i], NULL, 0) == 0) (*fixed)++;
    } else if (place_tile(h, ids[i], tabs[i]) | fix_tile_name(h, ids[i])) {
      (*fixed)++;
    }
  }
  folders_defer_install(0);
  folders_install_pending(h);
  for (int i = 0; i < n; i++)
    if (missing[i] && !tile_present(h, ids[i])) repair_failed(ids[i]);
  return 0;
}

/* Removes a directory and everything in it. Only used on folder tile directories of ours (HHFD...). */
static void rm_tree(const char *path, int depth) {
  DIR *d = opendir(path);
  if (d) {
    struct dirent *e;
    while ((e = readdir(d))) {
      if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
      char p[600];
      snprintf(p, sizeof(p), "%s/%s", path, e->d_name);
      struct stat sb;
      if (lstat(p, &sb) != 0) continue;
      if (S_ISDIR(sb.st_mode)) {
        if (depth < 6) rm_tree(p, depth + 1);
      } else {
        unlink(p);
      }
    }
    closedir(d);
  }
  rmdir(path);
}

/* A folder tile with no folder behind it (one that was deleted, or left from an older version) comes
 * back as a blank tile every time another tool re-registers the games, because the console finds its
 * directory again. This removes the tile and the whole directory, for ids that start with HHFD and are
 * not in the list of folders. */
static int g_sweep_tiles;
int folders_sweep_tiles_removed(void) {
  int n = g_sweep_tiles;
  g_sweep_tiles = 0;
  return n;
}

int folders_sweep_orphans(hh_t *h, int *removed) {
  *removed = 0;
  if (h->nusers == 0 || g_busy > 0) return 0;
  char cand[64][16];
  int nc = 0;
  DIR *d = opendir(F.app_dir);
  if (d) {
    struct dirent *e;
    while ((e = readdir(d)) && nc < 64)
      if (folders_is_folder(e->d_name) && strlen(e->d_name) < 16) snprintf(cand[nc++], 16, "%s", e->d_name);
    closedir(d);
  }
  for (int u = 0; u < h->nusers; u++) {
    char sql[200];
    snprintf(sql, sizeof(sql), "SELECT titleId FROM main.\"tbl_iconinfo_%s\" WHERE titleId LIKE 'HHFD%%'", h->users[u]);
    sqlite3_stmt *q = prep(h, sql);
    while (q && sqlite3_step(q) == SQLITE_ROW && nc < 64) {
      const char *t = (const char *)sqlite3_column_text(q, 0);
      int dup = 0;
      for (int i = 0; t && i < nc; i++) dup |= !strcmp(cand[i], t);
      if (t && !dup && folders_is_folder(t) && strlen(t) < 16) snprintf(cand[nc++], 16, "%s", t);
    }
    if (q) sqlite3_finalize(q);
  }
  /* The folders are read AFTER the directories and tiles were listed: a folder that is being created has
   * its record first and its files afterwards, so anything listed above has its record by now. Reading
   * them in the other order could take a folder that was just created for a leftover one. */
  sqlite3_stmt *st = prep(h, "SELECT title_id FROM hh.folders");
  if (!st) return -1;
  char known[FOLDER_MAX][16];
  int nk = 0, rc;
  while ((rc = sqlite3_step(st)) == SQLITE_ROW && nk < FOLDER_MAX)
    snprintf(known[nk++], 16, "%.15s", (const char *)sqlite3_column_text(st, 0));
  sqlite3_finalize(st);
  if (rc != SQLITE_DONE && nk < FOLDER_MAX) return -1; /* the list could not be read: remove nothing */

  for (int i = 0; i < nc; i++) {
    int isknown = 0;
    for (int k = 0; k < nk; k++) isknown |= !strcmp(known[k], cand[i]);
    if (isknown || g_busy > 0) continue;
    char dir[2100];
    snprintf(dir, sizeof(dir), "%s/%s", F.app_dir, cand[i]);
    struct stat sb;
    char mp[600] = "";
    if (g_meta_dir[0]) snprintf(mp, sizeof(mp), "%s/%s", g_meta_dir, cand[i]);
    int had_dir = stat(dir, &sb) == 0, had_meta = mp[0] && stat(mp, &sb) == 0, had_tile = tile_present(h, cand[i]);
    int un = plat_app_uninstall(cand[i]);
    purge_tile_rows(h, cand[i]);
    rm_tree(dir, 0);
    remove_meta_dir(cand[i]);
    hh_log("folder %s: no folder of ours behind this tile, removed it and its files (uninstall 0x%08X; found: directory %s, appmeta copy %s, tile in app.db %s; tile in app.db afterwards: %s)",
           cand[i], (unsigned)un, had_dir ? "yes" : "no", had_meta ? "yes" : "no", had_tile ? "yes" : "no",
           tile_present(h, cand[i]) ? "yes" : "no");
    if (had_tile) g_sweep_tiles++; /* it was on the home screen: that needs a redraw */
    (*removed)++;
    int ns = __atomic_load_n(&g_nswept, __ATOMIC_ACQUIRE);
    if (ns < 16) {
      snprintf(g_swept_ids[ns], sizeof(g_swept_ids[0]), "%s", cand[i]);
      __atomic_store_n(&g_nswept, ns + 1, __ATOMIC_RELEASE);
    }
  }
  __atomic_store_n(&g_sweep_ran, 1, __ATOMIC_RELEASE);
  return 0;
}


int folders_preview(hh_t *h, const char *items_csv, const char *color, int style,
                    unsigned char **png, size_t *png_len) {
  char paths[ICON_COLLAGE_MAX][512];
  const char *ptrs[ICON_COLLAGE_MAX] = {NULL};
  int n = 0;
  const char *p = items_csv ? items_csv : "";
  while (*p && n < ICON_COLLAGE_MAX) {
    char tid[16];
    size_t k = 0;
    while (p[k] && p[k] != ',' && k < sizeof(tid) - 1) {
      tid[k] = p[k];
      k++;
    }
    tid[k] = '\0';
    p += k;
    while (*p && *p != ',') p++;
    if (*p == ',') p++;
    if (hh_icon_path(h, tid, paths[n], sizeof(paths[n])) == 0) ptrs[n] = paths[n];
    n++;
  }
  if (!icon_valid_color(color)) color = "blue";
  if (style < 0 || style >= ICON_STYLES) style = 0;
  return icon_collage(ptrs, n, color, style, png, png_len);
}

const char *folders_app_dir(void) { return F.app_dir; }

int folders_reapply(hh_t *h, int *fixed) { return reapply_impl(h, fixed, 0, 0); }
int folders_reapply_patient(hh_t *h, int *fixed, long quiet) { return reapply_impl(h, fixed, 1, quiet); }

void folders_remove_all_tiles(hh_t *h) {
  sqlite3_stmt *st = prep(h, "SELECT title_id FROM hh.folders");
  if (!st) return;
  char ids[FOLDER_MAX][16];
  int n = 0;
  while (sqlite3_step(st) == SQLITE_ROW && n < FOLDER_MAX)
    snprintf(ids[n++], 16, "%s", sqlite3_column_text(st, 0));
  sqlite3_finalize(st);
  for (int i = 0; i < n; i++) {
    plat_app_uninstall(ids[i]);
    remove_tile_files(ids[i]);
  }
}

/* A folder without a background whose database entry still points at a file that is gone (left by taking a background
 * away) shows black for a while on the home screen: clear such entries. */
int folders_clear_stale_bg(hh_t *h) {
  char ids[FOLDER_MAX][16];
  int n = folders_ids(h, ids, FOLDER_MAX), cleared = 0;
  for (int i = 0; i < n; i++) {
    char bgp[400];
    if (folders_bg_path(ids[i], bgp, sizeof(bgp)) == 0) continue;
    cleared += custom_folder_bg_check(h, ids[i], 1);
  }
  return cleared;
}

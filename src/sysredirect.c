#include "sysredirect.h"

#include <ctype.h>
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>


#include "log.h"
#include "platform.h"
#include "strbuf.h"
#include "../third_party/account_activation/npdat_auth.h"   /* ProsperoMgr (notmaj0r, GPL-3.0): the fake sign-in templates */
#include "../third_party/account_activation/npdat_config.h"

#define URL_MAX 400

static char g_dir[320];
static char g_appinfo[320];

static const struct {
  const char *id, *name;
} TILES[] = {{"NPXS40047", "PlayStation Store"}, {"NPXS40037", "PlayStation Plus"}, {"NPXS40063", "Welcome"}};
#define NTILES ((int)(sizeof(TILES) / sizeof(TILES[0])))
static void tile_look(hh_t *h, int mode);

/* Links offered in the menu's list (name, link, and the name the tile itself gets — the same as the menu name
 * for every preset here). Anything else can be typed in; a typed web address gets the tile name "Website". */
static const struct {
  const char *name, *url, *tile_name;
} PRESETS[] = {{"Trophies", "pstc:browse", "Trophies"},
              {"Saved Data", "pssettings:play?function=savedata_ps4", "Saved Data"}, /* despite the function name, this opens save data management for all games, not only PS4 ones */
              {"SSD Storage", "pssettings:play?mode=settings&function=storage&storage=internal&userid=", "SSD Storage"},
              {"Network Settings", "pssettings:play?mode=settings&function=network", "Network Settings"},
              {"Controller Settings", "pssettings:play?mode=settings&function=controller", "Controller Settings"},
              {"Debug Settings", "pssettings:play?function=debug_settings", "Debug Settings"},
              {"Remote Play", "psgm:play?id=NPXS40074", "Remote Play"},
              {"Share Play", "psgm:play?id=NPXS40099", "Share Play"},
              {"Game Streaming", "psgm:play?id=NPXS40106", "Game Streaming"},
              {"Disc Player", "psgm:play?id=NPXS40140&arg=mode%3Dplay", "Disc Player"},
              {"Media Gallery", "psmediagallery", "Media Gallery"},
              {NULL, NULL, NULL}};
#define NPRESETS ((int)(sizeof(PRESETS) / sizeof(PRESETS[0])) - 1)

void sysredirect_init(const char *data_dir, const char *appinfo_db_path) {
  snprintf(g_dir, sizeof(g_dir), "%s/redirect", data_dir);
  snprintf(g_appinfo, sizeof(g_appinfo), "%s", appinfo_db_path && appinfo_db_path[0] ? appinfo_db_path : "/system_data/priv/mms/appinfo.db");
  mkdir(g_dir, 0777);
}

static sqlite3 *open_info(void);

int sysredirect_is(const char *tid) {
  for (int i = 0; i < NTILES; i++)
    if (!strcmp(TILES[i].id, tid)) return 1;
  return 0;
}

/* ---- the saved state: four lines, same as before, plus two more added later for the tile's own name (what it
 * had before we touched it, and what we set it to; both stay empty for a plain custom link with no name of its
 * own, and for a state file from before this was added). The first three are what the tile held before
 * ("=value" or "-" for nothing): pprDeeplinkUri, the DEEPLINK_URI inside AppInfoJson, the appinfo.db row. The
 * fourth is the link we set. ---- */
typedef struct {
  char orig_ppr[URL_MAX + 4], orig_json[URL_MAX + 4], orig_info[URL_MAX + 4], url[URL_MAX + 4];
  char orig_name[128], name[128];
} state_t;

static void state_path(const char *tid, char *out, size_t n) { snprintf(out, n, "%s/%s.txt", g_dir, tid); }

static int state_load(const char *tid, state_t *s) {
  char p[400], *f[4] = {s->orig_ppr, s->orig_json, s->orig_info, s->url};
  memset(s, 0, sizeof(*s));
  state_path(tid, p, sizeof(p));
  FILE *fp = fopen(p, "r");
  if (!fp) return -1;
  for (int i = 0; i < 4; i++) {
    if (!fgets(f[i], URL_MAX + 4, fp)) {
      fclose(fp);
      return -1;
    }
    f[i][strcspn(f[i], "\r\n")] = 0;
  }
  /* the two name lines are optional: missing in a file written before this was added */
  if (fgets(s->orig_name, sizeof(s->orig_name), fp)) s->orig_name[strcspn(s->orig_name, "\r\n")] = 0;
  if (fgets(s->name, sizeof(s->name), fp)) s->name[strcspn(s->name, "\r\n")] = 0;
  fclose(fp);
  return s->url[0] ? 0 : -1;
}

static int state_save(const char *tid, const state_t *s) {
  char p[400], t[420];
  state_path(tid, p, sizeof(p));
  snprintf(t, sizeof(t), "%s.tmp", p);
  mkdir(g_dir, 0777);
  FILE *fp = fopen(t, "w");
  if (!fp) return -1;
  fprintf(fp, "%s\n%s\n%s\n%s\n%s\n%s\n", s->orig_ppr, s->orig_json, s->orig_info, s->url, s->orig_name, s->name);
  if (fclose(fp)) {
    unlink(t);
    return -1;
  }
  return rename(t, p);
}

int sysredirect_custom(const char *tid) {
  state_t s;
  return sysredirect_is(tid) && state_load(tid, &s) == 0;
}

int sysredirect_custom_ids(char (*ids)[16], int max) {
  int n = 0;
  for (int i = 0; i < NTILES && n < max; i++)
    if (sysredirect_custom(TILES[i].id)) snprintf(ids[n++], 16, "%s", TILES[i].id);
  return n;
}

/* ---- the databases ---- */
/* what a value looks like in the saved state */
static void enc(const char *v, char *out, size_t n) {
  if (v) snprintf(out, n, "=%s", v);
  else snprintf(out, n, "-");
}

/* reads the two values the tile holds in app.db; -1 if the console has no such columns */
static int read_app(hh_t *h, const char *tid, char *ppr, size_t pn, char *js, size_t jn, int *has_ppr, int *has_js) {
  sqlite3_stmt *st = NULL;
  *has_ppr = *has_js = 0;
  ppr[0] = js[0] = 0;
  if (sqlite3_prepare_v2(h->db,
                         "SELECT pprDeeplinkUri, CASE WHEN json_valid(AppInfoJson) THEN json_extract(AppInfoJson,'$.DEEPLINK_URI') END "
                         "FROM main.tbl_contentinfo WHERE titleId=?1",
                         -1, &st, NULL) != SQLITE_OK)
    return -1;
  sqlite3_bind_text(st, 1, tid, -1, SQLITE_STATIC);
  int rc = -1;
  if (sqlite3_step(st) == SQLITE_ROW) {
    const unsigned char *a = sqlite3_column_text(st, 0), *b = sqlite3_column_text(st, 1);
    if (a) {
      snprintf(ppr, pn, "%s", a);
      *has_ppr = 1;
    }
    if (b) {
      snprintf(js, jn, "%s", b);
      *has_js = 1;
    }
    rc = 0;
  }
  sqlite3_finalize(st);
  return rc;
}

static int exec1(sqlite3 *db, const char *sql, const char *a, const char *b, const char *c) {
  sqlite3_stmt *st = NULL;
  if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return -1;
  const char *v[3] = {a, b, c};
  for (int i = 0; i < 3; i++)
    if (v[i]) sqlite3_bind_text(st, i + 1, v[i], -1, SQLITE_STATIC);
  int rc = sqlite3_step(st) == SQLITE_DONE ? sqlite3_changes(db) : -1;
  sqlite3_finalize(st);
  return rc;
}

/* appinfo.db: the row's value, or NULL when there is no row (or no file). Returns -1 if the database can't be used. */
static sqlite3 *open_info(void) {
  sqlite3 *db = NULL;
  /* No access() check first: it is opened directly, the way JailbreakStore does (without CREATE, so a missing file is
   * never made). On the console the check said no for appinfo.db while the file was there. */
  if (sqlite3_open_v2(g_appinfo, &db, SQLITE_OPEN_READWRITE, NULL) != SQLITE_OK) {
    sqlite3_close(db);
    return NULL;
  }
  sqlite3_busy_timeout(db, 5000);
  return db;
}

/* A folder tile HSM removes (deleted, or one it has no folder for) leaves appinfo.db too: the console fills app.db from
 * there and brought old folders back after it put back an old copy of its databases. Only folder ids (HHFD...). */
int sysredirect_appinfo_forget(const char *tid) {
  if (strncmp(tid, "HHFD", 4) || strlen(tid) != 9) return 0;
  sqlite3 *db = open_info();
  if (!db) return -1;
  char cid[32];
  snprintf(cid, sizeof(cid), "cid:local:%s", tid);
  int a = exec1(db, "DELETE FROM tbl_appinfo WHERE titleId=?1", tid, NULL, NULL);
  int c = exec1(db, "DELETE FROM tbl_conceptinfo WHERE local_concept_id=?1", cid, NULL, NULL);
  sqlite3_close(db);
  if (a > 0 || c > 0) hh_log("folder %s: removed from appinfo.db too (%d + %d row(s))", tid, a > 0 ? a : 0, c > 0 ? c : 0);
  return a < 0 && c < 0 ? -1 : 0;
}

static int read_info(const char *tid, char *out, size_t n, int *has) {
  *has = 0;
  out[0] = 0;
  sqlite3 *db = open_info();
  if (!db) return -1;
  sqlite3_stmt *st = NULL;
  int rc = -1;
  if (sqlite3_prepare_v2(db, "SELECT val FROM tbl_appinfo WHERE titleId=?1 AND key='DEEPLINK_URI'", -1, &st, NULL) == SQLITE_OK) {
    sqlite3_bind_text(st, 1, tid, -1, SQLITE_STATIC);
    int s = sqlite3_step(st);
    if (s == SQLITE_ROW) {
      const unsigned char *v = sqlite3_column_text(st, 0);
      if (v) {
        snprintf(out, n, "%s", v);
        *has = 1;
      }
    }
    rc = (s == SQLITE_ROW || s == SQLITE_DONE) ? 0 : -1;
    sqlite3_finalize(st);
  }
  sqlite3_close(db);
  return rc;
}

/* the tile's own display name (the first user that has it set). */
static int read_tile_name(hh_t *h, const char *tid, char *out, size_t n) {
  out[0] = '\0';
  for (int i = 0; i < h->nusers; i++) {
    char sql[160];
    snprintf(sql, sizeof(sql), "SELECT titleName FROM main.\"tbl_iconinfo_%s\" WHERE titleId=?1", h->users[i]);
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(h->db, sql, -1, &st, NULL) == SQLITE_OK) {
      sqlite3_bind_text(st, 1, tid, -1, SQLITE_STATIC);
      if (sqlite3_step(st) == SQLITE_ROW && sqlite3_column_text(st, 0)) snprintf(out, n, "%s", sqlite3_column_text(st, 0));
    }
    if (st) sqlite3_finalize(st);
    if (out[0]) return 1;
  }
  return 0;
}

/* the tile's localConceptId, used by the concept tables below; empty if there is none. */
static void read_local_concept_id(hh_t *h, const char *tid, char *out, size_t n) {
  out[0] = '\0';
  sqlite3_stmt *st = NULL;
  if (sqlite3_prepare_v2(h->db, "SELECT localConceptId FROM main.tbl_contentinfo WHERE titleId=?1", -1, &st, NULL) == SQLITE_OK) {
    sqlite3_bind_text(st, 1, tid, -1, SQLITE_STATIC);
    if (sqlite3_step(st) == SQLITE_ROW && sqlite3_column_text(st, 0)) snprintf(out, n, "%s", sqlite3_column_text(st, 0));
  }
  if (st) sqlite3_finalize(st);
}

static int one_update_db(sqlite3 *db, const char *sql, const char *name, const char *key) {
  sqlite3_stmt *st = NULL;
  int rows = 0;
  if (!db) return 0;
  if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK) {
    sqlite3_bind_text(st, 1, name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, key, -1, SQLITE_STATIC);
    if (sqlite3_step(st) == SQLITE_DONE) rows = sqlite3_changes(db);
  }
  if (st) sqlite3_finalize(st);
  return rows;
}

static int one_update(hh_t *h, const char *sql, const char *name, const char *key) {
  return one_update_db(h->db, sql, name, key);
}

/* Writes the tile's whole name identity, the same places JailbreakStore writes them (bar the icon file and
 * icon0Info, which are left alone — folders and tiles already have their own picture handling): app.db's
 * tbl_contentinfo titleName and AppInfoJson TITLE/TITLE_01 fields, tbl_conceptmetadata's conceptName, every user's
 * tbl_iconinfo_<user>.titleName and tbl_concepticoninfo_<user> conceptName/primaryTitleName; and, in appinfo.db
 * (a separate database — JailbreakStore writes these after reopening appinfo.db, not in app.db), tbl_appinfo's
 * TITLE/TITLE_01 and tbl_conceptinfo's concept_name/concept_name_01. Returns the number of rows changed. */
static int write_full_name(hh_t *h, const char *tid, const char *name) {
  int rows = 0;
  sqlite3_stmt *st = NULL;
  if (sqlite3_prepare_v2(h->db,
        "UPDATE main.tbl_contentinfo SET titleName=?1, AppInfoJson=CASE WHEN json_valid(AppInfoJson) THEN "
        "json_set(json_set(AppInfoJson,'$.TITLE',?1),'$.TITLE_01',?1) ELSE AppInfoJson END WHERE titleId=?2",
        -1, &st, NULL) == SQLITE_OK) {
    sqlite3_bind_text(st, 1, name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, tid, -1, SQLITE_STATIC);
    if (sqlite3_step(st) == SQLITE_DONE) rows += sqlite3_changes(h->db);
  }
  if (st) sqlite3_finalize(st);

  char cid[40];
  read_local_concept_id(h, tid, cid, sizeof(cid));
  if (cid[0]) {
    rows += one_update(h, "UPDATE main.tbl_conceptmetadata SET conceptName=?1 WHERE localConceptId=?2", name, cid);
  }

  for (int i = 0; i < h->nusers; i++) {
    char sql[160];
    snprintf(sql, sizeof(sql), "UPDATE main.\"tbl_iconinfo_%s\" SET titleName=?1 WHERE titleId=?2", h->users[i]);
    rows += one_update(h, sql, name, tid);
    if (cid[0]) {
      snprintf(sql, sizeof(sql), "UPDATE main.\"tbl_concepticoninfo_%s\" SET conceptName=?1, primaryTitleName=?1 WHERE localConceptId=?2", h->users[i]);
      rows += one_update(h, sql, name, cid);
    }
  }

  sqlite3 *db = open_info();
  if (db) {
    exec1(db, "UPDATE tbl_appinfo SET val=?1 WHERE titleId=?2 AND key='TITLE'", name, tid, NULL);
    exec1(db, "UPDATE tbl_appinfo SET val=?1 WHERE titleId=?2 AND key='TITLE_01'", name, tid, NULL);
    if (cid[0]) {
      rows += one_update_db(db, "UPDATE tbl_conceptinfo SET val=?1 WHERE local_concept_id=?2 AND key='concept_name'", name, cid);
      rows += one_update_db(db, "UPDATE tbl_conceptinfo SET val=?1 WHERE local_concept_id=?2 AND key='concept_name_01'", name, cid);
    }
    sqlite3_close(db);
  }
  return rows;
}

/* ---- the tile's own param.json (its metaDataPath folder) ----
 * An install reads the tile's name from this file again, so a name kept only in the databases is put back to the
 * file's name by every install. The first write keeps the file as it was in <data>/redirect/<tid>.param.json.orig;
 * that copy is put back by "Use the original", by "no name", and by Undo everything. */
static int param_path(hh_t *h, const char *tid, char *out, size_t n) {
  out[0] = '\0';
  sqlite3_stmt *st = NULL;
  if (sqlite3_prepare_v2(h->db, "SELECT metaDataPath FROM main.tbl_contentinfo WHERE titleId=?1", -1, &st, NULL) == SQLITE_OK) {
    sqlite3_bind_text(st, 1, tid, -1, SQLITE_STATIC);
    if (sqlite3_step(st) == SQLITE_ROW && sqlite3_column_text(st, 0))
      snprintf(out, n, "%s/param.json", (const char *)sqlite3_column_text(st, 0));
  }
  if (st) sqlite3_finalize(st);
  return out[0] ? 0 : -1;
}

static char *read_file(const char *path, long *len) {
  FILE *f = fopen(path, "rb");
  if (!f) return NULL;
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (n < 0 || n > 1 << 20) {
    fclose(f);
    return NULL;
  }
  char *b = malloc((size_t)n + 1);
  if (b && fread(b, 1, (size_t)n, f) != (size_t)n) {
    free(b);
    b = NULL;
  }
  fclose(f);
  if (b) {
    b[n] = '\0';
    *len = n;
  }
  return b;
}

/* writes the whole file: a new file next to it, then renamed over it; if that can't be done, written in place */
static int write_file(const char *path, const char *data, size_t len, char *why, size_t wn) {
  char tmp[460];
  snprintf(tmp, sizeof(tmp), "%s.hsmtmp", path);
  FILE *f = fopen(tmp, "wb");
  if (f) {
    int ok = fwrite(data, 1, len, f) == len;
    ok = (fclose(f) == 0) && ok;
    if (ok && rename(tmp, path) == 0) return 0;
    unlink(tmp);
  }
  f = fopen(path, "wb");
  if (!f) {
    snprintf(why, wn, "%s", strerror(errno));
    return -1;
  }
  int ok = fwrite(data, 1, len, f) == len;
  ok = (fclose(f) == 0) && ok;
  if (!ok) snprintf(why, wn, "%s", strerror(errno));
  return ok ? 0 : -1;
}

/* every "titleName": "..." in the file gets name; returns a new buffer (NULL when there is none) */
static char *json_set_titles(const char *src, const char *name, int *count) {
  char esc[400];
  size_t e = 0;
  for (const unsigned char *c = (const unsigned char *)name; *c && e < sizeof(esc) - 8; c++) {
    if (*c == '"' || *c == '\\') { esc[e++] = '\\'; esc[e++] = (char)*c; }
    else if (*c < 32) { snprintf(esc + e, sizeof(esc) - e, "\\u%04x", *c); e += 6; }
    else esc[e++] = (char)*c;
  }
  esc[e] = '\0';
  size_t cap = strlen(src) + 64, used = 0;
  char *out = malloc(cap);
  if (!out) return NULL;
  *count = 0;
  const char *p = src;
  for (;;) {
    const char *k = strstr(p, "\"titleName\"");
    const char *v = NULL, *end = NULL;
    if (k) {
      v = k + 11;
      while (*v == ' ' || *v == '\t' || *v == '\r' || *v == '\n') v++;
      if (*v == ':') {
        v++;
        while (*v == ' ' || *v == '\t' || *v == '\r' || *v == '\n') v++;
      } else v = NULL;
      if (v && *v == '"') {
        end = v + 1;
        while (*end && *end != '"') end += (*end == '\\' && end[1]) ? 2 : 1;
        if (*end != '"') end = NULL;
      } else v = NULL;
    }
    size_t keep = (k && v && end) ? (size_t)(v + 1 - p) : strlen(p);
    size_t need = used + keep + strlen(esc) + 2 + (k ? 0 : 1);
    if (need >= cap) {
      cap = need * 2;
      char *nb = realloc(out, cap);
      if (!nb) { free(out); return NULL; }
      out = nb;
    }
    memcpy(out + used, p, keep);
    used += keep;
    if (!(k && v && end)) {
      if (k && !(v && end)) { /* a "titleName" that isn't a plain string value: copy the rest as it is */ }
      break;
    }
    memcpy(out + used, esc, strlen(esc));
    used += strlen(esc);
    out[used++] = '"';
    p = end + 1;
    (*count)++;
  }
  out[used] = '\0';
  return out;
}

static void param_backup_path(const char *tid, char *out, size_t n) { snprintf(out, n, "%s/%s.param.json.orig", g_dir, tid); }

/* name: the tile's new name in its param.json; NULL: the kept original back */
static void param_name(hh_t *h, const char *tid, const char *name) {
  char path[400], bak[400], why[160] = "";
  param_backup_path(tid, bak, sizeof(bak));
  if (!name) {
    long n = 0;
    char *orig = read_file(bak, &n);
    if (!orig) return; /* nothing of ours */
    if (param_path(h, tid, path, sizeof(path)) || write_file(path, orig, (size_t)n, why, sizeof(why))) {
      hh_log("redirect %s: couldn't put the tile's own param.json back (%s): %s", tid, path[0] ? path : "no metaDataPath", why[0] ? why : "-");
    } else {
      unlink(bak);
      hh_log("redirect %s: the tile's own param.json is back as it was (%s)", tid, path);
    }
    free(orig);
    return;
  }
  if (param_path(h, tid, path, sizeof(path))) {
    hh_log("redirect %s: the tile has no metaDataPath, its param.json is left alone", tid);
    return;
  }
  long n = 0;
  char *cur = read_file(path, &n);
  if (!cur) {
    hh_log("redirect %s: couldn't read the tile's own param.json (%s): %s", tid, path, strerror(errno));
    return;
  }
  if (access(bak, F_OK) != 0 && write_file(bak, cur, (size_t)n, why, sizeof(why))) {
    hh_log("redirect %s: couldn't keep a copy of the tile's own param.json (%s), it is left alone", tid, why);
    free(cur);
    return;
  }
  int count = 0;
  char *nw = json_set_titles(cur, name, &count);
  if (!nw || count == 0) {
    hh_log("redirect %s: the tile's own param.json (%s) has no titleName, it is left alone", tid, path);
  } else if (!strcmp(nw, cur)) {
    /* already ours */
  } else if (write_file(path, nw, strlen(nw), why, sizeof(why))) {
    hh_log("redirect %s: couldn't write the name into the tile's own param.json (%s): %s", tid, path, why);
  } else {
    hh_log("redirect %s: the name \"%s\" is written into the tile's own param.json too (%s, %d place(s)), the original is kept", tid, name, path, count);
  }
  free(nw);
  free(cur);
}

/* puts the three places to the given values (NULL = remove). Returns 0, or -1 with err. */
static int write_all(hh_t *h, const char *tid, const char *ppr, const char *js, const char *info, char *err, size_t errsz) {
  if (sqlite3_exec(h->db, "BEGIN IMMEDIATE", NULL, NULL, NULL) != SQLITE_OK) {
    snprintf(err, errsz, "The console's database is busy. Try again in a moment.");
    return -1;
  }
  int a = exec1(h->db, "UPDATE main.tbl_contentinfo SET pprDeeplinkUri=?1 WHERE titleId=?2", ppr, tid, NULL);
  int b;
  if (js)
    b = exec1(h->db,
              "UPDATE main.tbl_contentinfo SET AppInfoJson=CASE WHEN json_valid(AppInfoJson) THEN json_set(AppInfoJson,'$.DEEPLINK_URI',?1) "
              "ELSE AppInfoJson END WHERE titleId=?2",
              js, tid, NULL);
  else
    b = exec1(h->db,
              "UPDATE main.tbl_contentinfo SET AppInfoJson=CASE WHEN json_valid(AppInfoJson) THEN json_remove(AppInfoJson,'$.DEEPLINK_URI') "
              "ELSE AppInfoJson END WHERE titleId=?1",
              tid, NULL, NULL);
  if (a < 0 || b < 0) {
    sqlite3_exec(h->db, "ROLLBACK", NULL, NULL, NULL);
    snprintf(err, errsz, "The console's database refused the change.");
    return -1;
  }
  sqlite3_exec(h->db, "COMMIT", NULL, NULL, NULL);
  sqlite3 *db = open_info();
  if (db) {
    if (info) {
      int had = 0;
      char cur[URL_MAX + 4];
      read_info(tid, cur, sizeof(cur), &had);
      if (had) {
        exec1(db, "UPDATE tbl_appinfo SET val=?1 WHERE titleId=?2 AND key='DEEPLINK_URI'", info, tid, NULL);
      } else {
        char meta[64] = "prior";
        sqlite3_stmt *st = NULL;
        if (sqlite3_prepare_v2(db, "SELECT metaDataId FROM tbl_appinfo WHERE titleId=?1 ORDER BY key='TITLE' DESC LIMIT 1", -1, &st, NULL) == SQLITE_OK) {
          sqlite3_bind_text(st, 1, tid, -1, SQLITE_STATIC);
          if (sqlite3_step(st) == SQLITE_ROW && sqlite3_column_text(st, 0)) snprintf(meta, sizeof(meta), "%s", sqlite3_column_text(st, 0));
          sqlite3_finalize(st);
        }
        exec1(db, "INSERT INTO tbl_appinfo (titleId, metaDataId, key, val) VALUES (?1, ?2, 'DEEPLINK_URI', ?3)", tid, meta, info);
      }
    } else {
      exec1(db, "DELETE FROM tbl_appinfo WHERE titleId=?1 AND key='DEEPLINK_URI'", tid, NULL, NULL);
    }
    sqlite3_close(db);
  }
  return 0;
}

/* A folder tile's link must point at the port Home Screen Manager listens on now. Where the tile holds one of our
 * own links (http://127.0.0.1:<port>/...) and it is not the wanted one, it is replaced; anything else it holds stays.
 * Returns 1 when something was changed, 0 when nothing was needed, -1 when the database wasn't usable. */
int sysredirect_relink(hh_t *h, const char *tid, const char *url) {
  static const char own[] = "http://127.0.0.1:";
  char ppr[URL_MAX + 4], js[URL_MAX + 4], info[URL_MAX + 4], err[200];
  int has_ppr = 0, has_js = 0, has_info = 0;
  if (read_app(h, tid, ppr, sizeof(ppr), js, sizeof(js), &has_ppr, &has_js) != 0) return -1;
  read_info(tid, info, sizeof(info), &has_info);
  int fix_ppr = has_ppr && !strncmp(ppr, own, sizeof(own) - 1) && strcmp(ppr, url);
  int fix_js = has_js && !strncmp(js, own, sizeof(own) - 1) && strcmp(js, url);
  int fix_info = has_info && !strncmp(info, own, sizeof(own) - 1) && strcmp(info, url);
  if (!fix_ppr && !fix_js && !fix_info) return 0;
  if (write_all(h, tid, has_ppr ? (fix_ppr ? url : ppr) : NULL, has_js ? (fix_js ? url : js) : NULL,
                has_info ? (fix_info ? url : info) : NULL, err, sizeof(err)) != 0) {
    hh_log("folder %s: the link couldn't be moved to the new port: %s", tid, err);
    return -1;
  }
  return 1;
}

/* ---- the calls ---- */
static int url_ok(const char *u) {
  size_t n = strlen(u);
  if (n < 3 || n > URL_MAX || !isalpha((unsigned char)u[0])) return 0;
  int colon = 0;
  for (size_t i = 0; i < n; i++) {
    unsigned char c = (unsigned char)u[i];
    if (c < 0x20 || c == 0x7f || c == ' ') return 0;
    if (c == ':') colon = 1;
    if (!colon && !isalnum(c) && c != '+' && c != '-' && c != '.') return 0;
  }
  /* "scheme:...", or a bare name like the console's own "psmediagallery" */
  return u[strlen(u) - 1] != ':';
}

/* which installed app a tile was pointed at when that app only opens a web page (its link is then that address):
 * <tile>.app holds its id, so the menu can show the app's name instead of the address */
static void app_file(const char *tid, char *out, size_t n) { snprintf(out, n, "%s/%s.app", g_dir, tid); }

static int set_unlocked(hh_t *h, const char *tid, const char *url, const char *name, char *err, size_t errsz) {
  if (!sysredirect_is(tid)) {
    snprintf(err, errsz, "That tile's link can't be changed.");
    return -1;
  }
  if (!url_ok(url)) {
    snprintf(err, errsz, "Type a link like https://example.com or a console link (no spaces, up to %d characters).", URL_MAX);
    return -1;
  }
  char ppr[URL_MAX + 4], js[URL_MAX + 4], info[URL_MAX + 4];
  int hp, hj, hi;
  char own[URL_MAX + 4], webapp[16] = "";
  if (!strncmp(url, "psgm:play?id=", 13) && strlen(url) < 40 && strchr(url + 13, '&') == NULL) {
    /* an app that only opens a web page (its tile's own link is a web address) can't be started with psgm:play,
     * it would start and do nothing: the tile opens that web address instead */
    char oj[8];
    int h1, h2;
    own[0] = '\0';
    if (read_app(h, url + 13, own, sizeof(own), oj, sizeof(oj), &h1, &h2) == 0 && h1 && (!strncmp(own, "http://", 7) || !strncmp(own, "https://", 8)) && url_ok(own)) {
      hh_log("redirect %s: %s is an app that only opens a web page, its own link %s is used instead", tid, url + 13, own);
      snprintf(webapp, sizeof(webapp), "%s", url + 13);
      url = own;
    }
  }
  if (read_app(h, tid, ppr, sizeof(ppr), js, sizeof(js), &hp, &hj) != 0) {
    snprintf(err, errsz, "This console's database has no launch link for that tile, so it can't be changed.");
    return -1;
  }
  state_t s;
  int first_time = state_load(tid, &s) != 0;
  if (first_time) { /* the first time: keep what the console has */
    read_info(tid, info, sizeof(info), &hi);
    enc(hp ? ppr : NULL, s.orig_ppr, sizeof(s.orig_ppr));
    enc(hj ? js : NULL, s.orig_json, sizeof(s.orig_json));
    enc(hi ? info : NULL, s.orig_info, sizeof(s.orig_info));
    read_tile_name(h, tid, s.orig_name, sizeof(s.orig_name)); /* stays empty if the tile has none */
  }
  snprintf(s.url, sizeof(s.url), "%s", url);
  char new_name[128];
  snprintf(new_name, sizeof(new_name), "%s", name ? name : "");
  if (write_all(h, tid, url, url, url, err, errsz)) return -1;
  if (strcmp(new_name, s.name)) {
    if (new_name[0]) {
      int r = write_full_name(h, tid, new_name);
      hh_log("redirect %s: tile renamed to \"%s\" (%d row(s))", tid, new_name, r);
      param_name(h, tid, new_name);
    } else if (s.name[0] && s.orig_name[0]) {
      int r = write_full_name(h, tid, s.orig_name);
      hh_log("redirect %s: no name wanted now, the tile's name is put back to \"%s\" (%d row(s))", tid, s.orig_name, r);
      param_name(h, tid, NULL);
    }
    snprintf(s.name, sizeof(s.name), "%s", new_name);
  }
  if (state_save(tid, &s)) {
    snprintf(err, errsz, "Couldn't save the original link: %s", strerror(errno));
    return -1;
  }
  {
    char af[400];
    app_file(tid, af, sizeof(af));
    FILE *f = webapp[0] ? fopen(af, "w") : NULL;
    if (f) {
      fprintf(f, "%s\n", webapp);
      fclose(f);
    } else if (!webapp[0]) {
      unlink(af);
    }
  }
  hh_log("redirect %s: now opens %s", tid, url);
  return 0;
}

static const char *dec(const char *e) { return e[0] == '=' ? e + 1 : NULL; }

static int reset_unlocked(hh_t *h, const char *tid, char *err, size_t errsz) {
  state_t s;
  if (!sysredirect_is(tid) || state_load(tid, &s) != 0) return 0; /* nothing of ours */
  if (write_all(h, tid, dec(s.orig_ppr), dec(s.orig_json), dec(s.orig_info), err, errsz)) return -1;
  if (s.name[0] && s.orig_name[0]) {
    int r = write_full_name(h, tid, s.orig_name);
    hh_log("redirect %s: tile name put back to \"%s\" (%d row(s))", tid, s.orig_name, r);
  }
  param_name(h, tid, NULL); /* the kept param.json, if there is one */
  char p[400];
  state_path(tid, p, sizeof(p));
  unlink(p);
  app_file(tid, p, sizeof(p));
  unlink(p);
  hh_log("redirect %s: original link back", tid);
  return 0;
}


#define ATTR_TID "NPXS40047" /* the PlayStation Store tile */

/* is this value already kept in the file? (the first value seen is the tile's own) */
static int attr_kept(const char *path, const char *table, const char *col) {
  FILE *f = fopen(path, "r");
  if (!f) return 0;
  char line[2048];
  size_t tl = strlen(table), cl = strlen(col);
  int found = 0;
  while (!found && fgets(line, sizeof(line), f))
    found = !strncmp(line, table, tl) && line[tl] == '\t' && !strncmp(line + tl + 1, col, cl) && line[tl + 1 + cl] == '\t';
  fclose(f);
  return found;
}

static int text_of(hh_t *h, const char *sql, const char *key, char *out, size_t n) {
  sqlite3_stmt *st = NULL;
  out[0] = '\0';
  int ok = 0;
  if (sqlite3_prepare_v2(h->db, sql, -1, &st, NULL) == SQLITE_OK) {
    if (key) sqlite3_bind_text(st, 1, key, -1, SQLITE_STATIC);
    if (sqlite3_step(st) == SQLITE_ROW) {
      if (sqlite3_column_text(st, 0)) snprintf(out, n, "%s", (const char *)sqlite3_column_text(st, 0));
      ok = 1;
    }
  }
  if (st) sqlite3_finalize(st);
  return ok;
}

/* ---- test: folder tiles of the Games tab get a game hub link (the page under a highlighted game: name, Play Game,
 * ratings, trophies), to see if the folder's name shows. The link is pshome:gamehub?titleId=<folder>, written where a
 * game has its own. A choice of two: the game hub (1, pshome:gamehub?titleId=<folder>) or the media hub the media apps have
 * (2, psmediahub:main?titleId=<folder>); the file's "mode" line says which. Places: every user's tbl_iconinfo hubAppUri, tbl_contentinfo pprHubAppUri (and hubAppUri where there is
 * one), AppInfoJson's HUBAPP_URI and appinfo.db's HUBAPP_URI. What each place held first is kept in
 * <data>/redirect/hubtest.orig ("cell", "json" or "info" lines, values as SQL literals, "-" for none) and put back when
 * the test is switched off. Media tab folders are left alone (they have their Start button). */
static void hub_file(char *out, size_t n) { snprintf(out, n, "%s/hubtest.orig", g_dir); }

/* 0 off, 1 game hub, 2 media hub */
int sysredirect_hub_test_on(void) {
  char f[400], line[64];
  hub_file(f, sizeof(f));
  FILE *fp = fopen(f, "r");
  if (!fp) return 0;
  int mode = 1;
  while (fgets(line, sizeof(line), fp))
    if (!strncmp(line, "mode\t", 5)) mode = atoi(line + 5) == 2 ? 2 : 1;
  fclose(fp);
  return mode;
}

static const char *hub_link_fmt(int mode) { return mode == 2 ? "psmediahub:main?titleId=%s" : "pshome:gamehub?titleId=%s"; }

/* writes the mode line (the file keeps everything else) */
static int hub_set_mode(const char *path, int mode) {
  char *old = NULL;
  size_t ol = 0;
  FILE *f = fopen(path, "r");
  if (f) {
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n > 0 && (old = malloc((size_t)n + 1))) {
      ol = fread(old, 1, (size_t)n, f);
      old[ol] = '\0';
    }
    fclose(f);
  }
  f = fopen(path, "w");
  if (!f) {
    free(old);
    return -1;
  }
  fprintf(f, "mode\t%d\n", mode);
  for (char *p = old; p && *p;) {
    char *e = strchr(p, '\n');
    size_t len = e ? (size_t)(e - p + 1) : strlen(p);
    if (strncmp(p, "mode\t", 5)) fwrite(p, 1, len, f);
    p += len;
  }
  fclose(f);
  free(old);
  return 0;
}

/* is a line starting with this prefix already kept? */
static int hub_kept(const char *path, const char *prefix) {
  FILE *f = fopen(path, "r");
  if (!f) return 0;
  char line[1200];
  size_t pl = strlen(prefix);
  int found = 0;
  while (!found && fgets(line, sizeof(line), f)) found = !strncmp(line, prefix, pl);
  fclose(f);
  return found;
}

static void hub_keep(const char *path, const char *prefix, const char *val) {
  if (hub_kept(path, prefix)) return;
  FILE *f = fopen(path, "a");
  if (!f) return;
  fprintf(f, "%s%s\n", prefix, val);
  fclose(f);
}

static int has_col(hh_t *h, const char *table, const char *col) {
  char sql[200], v[8];
  snprintf(sql, sizeof(sql), "SELECT 1 FROM pragma_table_info('%s') WHERE name=?1", table);
  return text_of(h, sql, col, v, sizeof(v));
}

/* one folder; returns how many places were changed */
static int hub_apply_one(hh_t *h, const char *tid, const char *path, int mode) {
  char link[64], sql[400], cur[1200], prefix[200];
  snprintf(link, sizeof(link), hub_link_fmt(mode), tid);
  int n = 0;
  struct { char table[64]; const char *col; } cells[40];
  int nc = 0;
  for (int u = 0; u < h->nusers && nc < 38; u++) {
    snprintf(cells[nc].table, 64, "tbl_iconinfo_%s", h->users[u]);
    cells[nc++].col = "hubAppUri";
  }
  snprintf(cells[nc].table, 64, "tbl_contentinfo");
  cells[nc++].col = "pprHubAppUri";
  snprintf(cells[nc].table, 64, "tbl_contentinfo");
  cells[nc++].col = "hubAppUri";
  for (int i = 0; i < nc; i++) {
    if (!has_col(h, cells[i].table, cells[i].col)) continue;
    snprintf(sql, sizeof(sql), "SELECT quote(\"%s\") FROM main.\"%s\" WHERE titleId=?1", cells[i].col, cells[i].table);
    if (!text_of(h, sql, tid, cur, sizeof(cur))) continue; /* no row */
    snprintf(prefix, sizeof(prefix), "cell\t%s\t%s\t%s\t", tid, cells[i].table, cells[i].col);
    hub_keep(path, prefix, cur);
    snprintf(sql, sizeof(sql), "UPDATE main.\"%s\" SET \"%s\"=?1 WHERE titleId=?2 AND \"%s\" IS NOT ?1", cells[i].table, cells[i].col, cells[i].col);
    int r = exec1(h->db, sql, link, tid, NULL);
    if (r > 0) n += r;
  }
  /* AppInfoJson */
  if (text_of(h, "SELECT CASE WHEN json_valid(AppInfoJson) THEN coalesce(quote(json_extract(AppInfoJson,'$.HUBAPP_URI')),'-') END "
                 "FROM main.tbl_contentinfo WHERE titleId=?1", tid, cur, sizeof(cur)) && cur[0]) {
    snprintf(prefix, sizeof(prefix), "json\t%s\t", tid);
    hub_keep(path, prefix, strcmp(cur, "NULL") ? cur : "-");
    int r = exec1(h->db, "UPDATE main.tbl_contentinfo SET AppInfoJson=json_set(AppInfoJson,'$.HUBAPP_URI',?1) "
                         "WHERE titleId=?2 AND json_valid(AppInfoJson) AND json_extract(AppInfoJson,'$.HUBAPP_URI') IS NOT ?1", link, tid, NULL);
    if (r > 0) n += r;
  }
  /* appinfo.db */
  sqlite3 *db = open_info();
  if (db) {
    sqlite3_stmt *st = NULL;
    int had = 0;
    char val[600] = "-";
    if (sqlite3_prepare_v2(db, "SELECT quote(val) FROM tbl_appinfo WHERE titleId=?1 AND key='HUBAPP_URI'", -1, &st, NULL) == SQLITE_OK) {
      sqlite3_bind_text(st, 1, tid, -1, SQLITE_STATIC);
      if (sqlite3_step(st) == SQLITE_ROW) {
        had = 1;
        snprintf(val, sizeof(val), "%s", sqlite3_column_text(st, 0) ? (const char *)sqlite3_column_text(st, 0) : "NULL");
      }
      sqlite3_finalize(st);
    }
    snprintf(prefix, sizeof(prefix), "info\t%s\t", tid);
    hub_keep(path, prefix, had ? val : "-");
    int r;
    if (had) {
      r = exec1(db, "UPDATE tbl_appinfo SET val=?1 WHERE titleId=?2 AND key='HUBAPP_URI' AND val IS NOT ?1", link, tid, NULL);
    } else {
      char meta[64] = "prior";
      st = NULL;
      if (sqlite3_prepare_v2(db, "SELECT metaDataId FROM tbl_appinfo WHERE titleId=?1 ORDER BY key='TITLE' DESC LIMIT 1", -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, tid, -1, SQLITE_STATIC);
        if (sqlite3_step(st) == SQLITE_ROW && sqlite3_column_text(st, 0)) snprintf(meta, sizeof(meta), "%s", sqlite3_column_text(st, 0));
        sqlite3_finalize(st);
      }
      r = exec1(db, "INSERT INTO tbl_appinfo (titleId, metaDataId, key, val) VALUES (?1, ?2, 'HUBAPP_URI', ?3)", tid, meta, link);
    }
    if (r > 0) n += r;
    sqlite3_close(db);
  }
  return n;
}

static int hub_apply(hh_t *h, int quiet) {
  char path[400];
  hub_file(path, sizeof(path));
  int mode = sysredirect_hub_test_on();
  if (!mode) return 0;
  char ids[100][16];
  int nf = 0;
  sqlite3_stmt *st = NULL;
  if (sqlite3_prepare_v2(h->db, "SELECT title_id FROM hh.folders WHERE tab='games' ORDER BY title_id", -1, &st, NULL) == SQLITE_OK) {
    while (nf < 100 && sqlite3_step(st) == SQLITE_ROW)
      if (sqlite3_column_text(st, 0)) snprintf(ids[nf++], 16, "%s", sqlite3_column_text(st, 0));
    sqlite3_finalize(st);
  }
  int total = 0;
  char names[800] = "";
  for (int i = 0; i < nf; i++) {
    int n = hub_apply_one(h, ids[i], path, mode);
    total += n;
    if (n) {
      size_t l = strlen(names);
      snprintf(names + l, sizeof(names) - l, "%s%s (%d)", l ? ", " : "", ids[i], n);
    }
  }
  if (total || !quiet)
    hh_log("folder name test: %s the %s link %s: %d value(s)%s%s (%d Games tab folder(s))", quiet ? "folders had lost" : "folders got",
           mode == 2 ? "media hub" : "game hub", mode == 2 ? "psmediahub:main?titleId=<folder>" : "pshome:gamehub?titleId=<folder>", total,
           names[0] ? ", " : "", names, nf);
  return total;
}

static int hub_restore(hh_t *h) {
  char path[400];
  hub_file(path, sizeof(path));
  FILE *f = fopen(path, "r");
  if (!f) return 0;
  char line[1400];
  int n = 0, bad = 0;
  sqlite3 *db = open_info();
  while (fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n")] = '\0';
    char *fld[6] = {0};
    int k = 0;
    for (char *p = line; k < 6 && p; k++) {
      fld[k] = p;
      p = strchr(p, '\t');
      if (p) *p++ = '\0';
    }
    char sql[1600];
    int r = -1;
    if (k == 5 && !strcmp(fld[0], "cell")) {
      snprintf(sql, sizeof(sql), "UPDATE main.\"%s\" SET \"%s\"=%s WHERE titleId=?1", fld[2], fld[3], fld[4]);
      r = exec1(h->db, sql, fld[1], NULL, NULL);
    } else if (k == 3 && !strcmp(fld[0], "json")) {
      if (!strcmp(fld[2], "-"))
        r = exec1(h->db, "UPDATE main.tbl_contentinfo SET AppInfoJson=json_remove(AppInfoJson,'$.HUBAPP_URI') WHERE titleId=?1 AND json_valid(AppInfoJson)", fld[1], NULL, NULL);
      else {
        snprintf(sql, sizeof(sql), "UPDATE main.tbl_contentinfo SET AppInfoJson=json_set(AppInfoJson,'$.HUBAPP_URI',%s) WHERE titleId=?1 AND json_valid(AppInfoJson)", fld[2]);
        r = exec1(h->db, sql, fld[1], NULL, NULL);
      }
    } else if (k == 3 && !strcmp(fld[0], "info")) {
      if (!db) r = -1;
      else if (!strcmp(fld[2], "-"))
        r = exec1(db, "DELETE FROM tbl_appinfo WHERE titleId=?1 AND key='HUBAPP_URI'", fld[1], NULL, NULL);
      else {
        snprintf(sql, sizeof(sql), "UPDATE tbl_appinfo SET val=%s WHERE titleId=?1 AND key='HUBAPP_URI'", fld[2]);
        r = exec1(db, sql, fld[1], NULL, NULL);
      }
    } else {
      continue;
    }
    if (r < 0) bad++;
    else n++;
  }
  fclose(f);
  if (db) sqlite3_close(db);
  if (!bad) unlink(path);
  hh_log("folder name test: off, the folders have their own hub link back (%d place(s)%s)", n, bad ? ", some couldn't be written, the file is kept" : "");
  return bad ? -1 : 0;
}

int sysredirect_hub_test(hh_t *h, int mode) {
  if (mode == 1 || mode == 2) {
    char path[400];
    hub_file(path, sizeof(path));
    if (hub_set_mode(path, mode)) {
      hh_log("folder name test: couldn't write %s", path);
      return -1;
    }
    return hub_apply(h, 0) < 0 ? -1 : 0;
  }
  return hub_restore(h);
}

/* right after a folder install: the new folder gets the media hub link at once (not at the next regular check) */
int sysredirect_hub_now(hh_t *h) { return sysredirect_hub_test_on() ? hub_apply(h, 1) : 0; }

/* The media hub link is the folders' look: put on by itself (also over the game hub link of an earlier build).
 * Undo Everything takes it off and removes the folders; new folders get it again. */
static void hub_default(hh_t *h) {
  if (sysredirect_hub_test_on() == 2) return;
  hh_log("folder look: the Games tab folders get the media hub link (name and Start button under the folder)");
  sysredirect_hub_test(h, 2);
}

static int clean_apply(hh_t *h, const char *tid, int quiet);
static int show_apply(hh_t *h, int quiet);
static int welcome_apply(hh_t *h, int quiet);
static void welcome_name_fix(hh_t *h);

/* Once per start: an earlier version added its own links to appinfo.db under the label of the first row it found
 * ("prior") while the console keeps them for system tiles and folders under "prior:shellapp", so some had the same value
 * twice. Where the console's own row is there, the extra copy goes. Only system tiles (NPXS...) and folders (HHFD...). */
static void info_dedupe_once(void) {
  static int done;
  if (done) return;
  done = 1;
  sqlite3 *db = open_info();
  if (!db) return;
  int n = exec1(db, "DELETE FROM tbl_appinfo WHERE key IN ('DEEPLINK_URI','HUBAPP_URI') AND (titleId LIKE 'NPXS%' OR titleId LIKE 'HHFD%') "
                    "AND metaDataId <> 'prior:shellapp' AND EXISTS (SELECT 1 FROM tbl_appinfo b WHERE b.titleId=tbl_appinfo.titleId "
                    "AND b.key=tbl_appinfo.key AND b.metaDataId='prior:shellapp')", NULL, NULL, NULL);
  sqlite3_close(db);
  if (n > 0) hh_log("appinfo.db: %d extra copy/copies of a link written by an earlier version taken away (the console's own row stays)", n);
}

/* Start-up only: a link the console changed while Home Screen Manager wasn't running (a rebuilt or restored database)
 * is written again. The regular check no longer looks at the links. */
static int links_check(hh_t *h) {
  int n = 0;
  for (int i = 0; i < NTILES; i++) {
    state_t s;
    char ppr[URL_MAX + 4], js[URL_MAX + 4], info[URL_MAX + 4], err[200];
    int hp, hj, hi;
    if (state_load(TILES[i].id, &s) != 0) continue;
    if (read_app(h, TILES[i].id, ppr, sizeof(ppr), js, sizeof(js), &hp, &hj) != 0) continue;
    int info_bad = read_info(TILES[i].id, info, sizeof(info), &hi) < 0;
    if (hp && hj && !strcmp(ppr, s.url) && !strcmp(js, s.url) && (hi || info_bad) && !strcmp(info, hi ? s.url : info)) continue;
    hh_log("redirect %s: at start-up the database had a different link than ours (%s): launch link %s, app info text %s, app info database %s", TILES[i].id, s.url,
           hp ? (ppr[0] ? ppr : "(empty)") : "(none)", hj ? (js[0] ? js : "(empty)") : "(none)", hi ? (info[0] ? info : "(empty)") : "(none)");
    if (write_all(h, TILES[i].id, s.url, s.url, s.url, err, sizeof(err)) == 0) {
      hh_log("redirect %s: ours is back", TILES[i].id);
      n++;
    }
  }
  return n;
}

static int reapply_unlocked(hh_t *h) {
  info_dedupe_once();
  for (int i = 0; i < NTILES; i++) clean_apply(h, TILES[i].id, 1); /* the clean-ups that are on */
  show_apply(h, 1);    /* PS+ / Welcome shown or not, as chosen */
  welcome_apply(h, 1); /* the Welcome values, if that is on */
  hub_default(h);
  if (sysredirect_hub_test_on()) hub_apply(h, 1); /* new folders, and what the console put back */
  /* The links themselves are no longer checked here: in all the installs tested on 13.60 the console never changed
   * one (the check only ever logged "still has our link"). The clean-up and the tile's name still are. */
  int n = 0;
  /* the tile's name, only for a tile where we actually asked for one */
  static int param_checked; /* once per start: the tile's own param.json has our name too (a name set by an earlier build) */
  for (int i = 0; i < NTILES; i++) {
    state_t s;
    if (state_load(TILES[i].id, &s) != 0 || !s.name[0]) continue;
    if (!param_checked) param_name(h, TILES[i].id, s.name);
    char cur[128];
    read_tile_name(h, TILES[i].id, cur, sizeof(cur));
    if (!strcmp(cur, s.name)) continue;
    int r = write_full_name(h, TILES[i].id, s.name);
    hh_log("redirect %s: the console had changed the tile's name to \"%s\", ours (\"%s\") is back (%d row(s))", TILES[i].id, cur, s.name, r);
    param_name(h, TILES[i].id, s.name); /* and in the tile's own param.json, where an install reads it from */
  }
  param_checked = 1;
  return n;
}

/* Choosing a link, "Use the original" and the regular check wait for each other. A change writes the database first
 * and saves which link is ours after; a check that ran in between took the new link for a console change and wrote
 * the old one back (seen: the Store tile got the game link of the change before back). */
static pthread_mutex_t g_rd_mx = PTHREAD_MUTEX_INITIALIZER;

int sysredirect_set(hh_t *h, const char *tid, const char *url, const char *name, char *err, size_t errsz) {
  pthread_mutex_lock(&g_rd_mx);
  int rc = set_unlocked(h, tid, url, name, err, errsz);
  tile_look(h, 2);
  pthread_mutex_unlock(&g_rd_mx);
  return rc;
}

int sysredirect_reset(hh_t *h, const char *tid, char *err, size_t errsz) {
  pthread_mutex_lock(&g_rd_mx);
  int rc = reset_unlocked(h, tid, err, errsz);
  tile_look(h, 2);
  pthread_mutex_unlock(&g_rd_mx);
  return rc;
}

/* the Store clean-up written again if the console took it away (during and right after a folder install) */
int sysredirect_clean_keep(hh_t *h) {
  if (!sysredirect_clean_any()) return 0;
  pthread_mutex_lock(&g_rd_mx);
  int n = 0;
  for (int i = 0; i < NTILES; i++) n += clean_apply(h, TILES[i].id, 1);
  tile_look(h, 2);
  pthread_mutex_unlock(&g_rd_mx);
  return n;
}

/* read-only look, for the three tiles whose link can be changed: whether the tile is shown, the values the Store
 * clean-up changes and the ones the Welcome Hub activation writes, so the log shows whether PlayStation Plus and Welcome
 * are like the Store tile and whether each has a row at all. Nothing is written.
 * mode 0 (start-up): one line per tile, and the values are remembered. mode 1 (the regular check): only the values that
 * changed since the last look are logged, old -> new. mode 2: remembered without a log line (after HSM's own changes
 * here, so those don't show as changes). */
#define LOOK_NCOL 15
static char g_look[3][2][LOOK_NCOL][120];
static int g_look_done;
static void tile_look(hh_t *h, int mode) {
  static const char *cols[LOOK_NCOL + 1] = {"visible", "hubAppUri", "pprHubAppUri", "appType", "appDrmType", "contentBadgeType",
                                            "pprAttribute3", "pprAgeLevel", "titleName", "installStatus", "dispLocation",
                                            "contentStatus", "viewCategory", "categoryType", "localConceptId", NULL};
  if (mode && !g_look_done) return; /* nothing remembered yet */
  for (int t = 0; t < NTILES && t < 3; t++) {
    char line[3000] = "", changed[1500] = "", tables[2][64];
    snprintf(tables[0], 64, "tbl_contentinfo");
    snprintf(tables[1], 64, "tbl_iconinfo_%s", h->nusers > 0 ? h->users[0] : "");
    for (int i = 0; i < (h->nusers > 0 ? 2 : 1); i++) {
      size_t l = strlen(line);
      snprintf(line + l, sizeof(line) - l, "%s%s:", i ? " | " : "", i ? "iconinfo" : "contentinfo");
      for (int c = 0; cols[c]; c++) {
        char sql[300], v[120];
        if (!has_col(h, tables[i], cols[c])) continue;
        snprintf(sql, sizeof(sql), "SELECT quote(\"%s\") FROM main.\"%s\" WHERE titleId=?1", cols[c], tables[i]);
        if (!text_of(h, sql, TILES[t].id, v, sizeof(v))) snprintf(v, sizeof(v), "(no row)");
        l = strlen(line);
        snprintf(line + l, sizeof(line) - l, " %s=%s", cols[c], v);
        if (mode == 1 && strcmp(g_look[t][i][c], v)) {
          l = strlen(changed);
          snprintf(changed + l, sizeof(changed) - l, "%s%s %s %s -> %s", l ? ", " : "", i ? "iconinfo" : "contentinfo", cols[c],
                   g_look[t][i][c], v);
        }
        snprintf(g_look[t][i][c], sizeof(g_look[t][i][c]), "%s", v);
      }
    }
    if (mode == 0)
      hh_log("tile look %s %s%s: %s", TILES[t].id, TILES[t].name,
             !strcmp(TILES[t].id, ATTR_TID) && sysredirect_clean_on() ? " (clean-up on)" : "", line);
    else if (mode == 1 && changed[0])
      hh_log("tile watch %s %s: changed since the last look: %s", TILES[t].id, TILES[t].name, changed);
  }
  g_look_done = 1;
}

int sysredirect_startup(hh_t *h) {
  pthread_mutex_lock(&g_rd_mx);
  tile_look(h, 0);
  welcome_name_fix(h);
  int n = links_check(h);
  n += reapply_unlocked(h);
  tile_look(h, 2);
  pthread_mutex_unlock(&g_rd_mx);
  return n;
}

int sysredirect_reapply(hh_t *h) {
  pthread_mutex_lock(&g_rd_mx);
  tile_look(h, 1); /* first: what changed before HSM writes anything back */
  int n = reapply_unlocked(h);
  tile_look(h, 2);
  pthread_mutex_unlock(&g_rd_mx);
  return n;
}


/* ---- log: which values of the Games tab folders change between two looks (app.db and appinfo.db), to see what
 * the console does differently when a folder is started with the media hub's Start button (leaving it with circle
 * gives an empty screen) and when it is started from the tile. Read-only. The first look only takes the values. ---- */
#define FW_MAX 64
static struct { char id[16]; char *snap; } g_fw[FW_MAX];

/* a value on one line: line breaks become \n, so a change is one line in the log and compares exactly */
static void fw_val(strbuf_t *sb, const char *v) {
  if (!v) {
    sb_puts(sb, "NULL");
    return;
  }
  for (int i = 0; v[i] && i < 300; i++) {
    if (v[i] == '\n') sb_puts(sb, "\\n");
    else if (v[i] == '\r') sb_puts(sb, "\\r");
    else sb_printf(sb, "%c", v[i]);
  }
}

static void fw_rows(sqlite3 *db, strbuf_t *sb, const char *table, const char *sql, const char *key) {
  sqlite3_stmt *st = NULL;
  if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return;
  sqlite3_bind_text(st, 1, key, -1, SQLITE_STATIC);
  for (int r = 0; sqlite3_step(st) == SQLITE_ROW; r++)
    for (int c = 0; c < sqlite3_column_count(st); c++) {
      const char *v = (const char *)sqlite3_column_text(st, c);
      sb_printf(sb, "%s[%d].%s=", table, r, sqlite3_column_name(st, c));
      fw_val(sb, v);
      sb_puts(sb, "\n");
    }
  sqlite3_finalize(st);
}

/* the value of "key=" in a snapshot (lines "key=value\n", starting with "\n"), or NULL */
static const char *fw_find(const char *snap, const char *key, size_t kl, size_t *vl) {
  for (const char *p = snap; (p = strchr(p, '\n')); p++) {
    if (!strncmp(p + 1, key, kl) && p[1 + kl] == '=') {
      const char *v = p + 2 + kl, *e = strchr(v, '\n');
      *vl = e ? (size_t)(e - v) : strlen(v);
      return v;
    }
  }
  return NULL;
}

void sysredirect_folder_watch(hh_t *h) {
  char ids[FW_MAX][16];
  int nf = 0;
  sqlite3_stmt *st = NULL;
  if (sqlite3_prepare_v2(h->db, "SELECT title_id FROM hh.folders WHERE tab='games' ORDER BY title_id", -1, &st, NULL) == SQLITE_OK) {
    while (nf < FW_MAX && sqlite3_step(st) == SQLITE_ROW)
      if (sqlite3_column_text(st, 0)) snprintf(ids[nf++], 16, "%s", sqlite3_column_text(st, 0));
    sqlite3_finalize(st);
  }
  /* and the last played game: the game or app (not a folder, not a system tile) with the highest order number */
  static char game[16];
  int with_game = 0;
  if (h->nusers > 0 && nf < FW_MAX) {
    char sql[300], g[16] = "";
    snprintf(sql, sizeof(sql), "SELECT titleId FROM main.\"tbl_iconinfo_%s\" WHERE titleId NOT LIKE 'HHFD%%' AND titleId NOT LIKE 'NPXS%%' "
                               "ORDER BY lastAccessIndex DESC LIMIT 1", h->users[0]);
    text_of(h, sql, NULL, g, sizeof(g));
    if (g[0]) {
      if (strcmp(g, game)) {
        for (int k = 0; k < FW_MAX; k++) /* a new last played game: its first look only takes the values */
          if (game[0] && !strcmp(g_fw[k].id, game)) {
            free(g_fw[k].snap);
            g_fw[k].snap = NULL;
            g_fw[k].id[0] = '\0';
          }
        hh_log("last played game watch: the last played game is %s%s%s%s", g, game[0] ? " (before: " : "", game, game[0] ? ")" : "");
        snprintf(game, sizeof(game), "%s", g);
      }
      snprintf(ids[nf++], 16, "%s", game);
      with_game = 1;
    }
  }
  sqlite3 *info = open_info();
  for (int i = 0; i < nf; i++) {
    strbuf_t sb;
    sb_init(&sb);
    sb_puts(&sb, "\n");
    char cid[64] = "", sql[300];
    text_of(h, "SELECT localConceptId FROM main.tbl_contentinfo WHERE titleId=?1", ids[i], cid, sizeof(cid));
    fw_rows(h->db, &sb, "tbl_contentinfo", "SELECT * FROM main.tbl_contentinfo WHERE titleId=?1", ids[i]);
    if (cid[0]) fw_rows(h->db, &sb, "tbl_conceptmetadata", "SELECT * FROM main.tbl_conceptmetadata WHERE localConceptId=?1", cid);
    for (int u = 0; u < h->nusers; u++) {
      char t[64];
      snprintf(t, sizeof(t), "tbl_iconinfo_%s", h->users[u]);
      snprintf(sql, sizeof(sql), "SELECT * FROM main.\"%s\" WHERE titleId=?1", t);
      fw_rows(h->db, &sb, t, sql, ids[i]);
      if (cid[0]) {
        snprintf(t, sizeof(t), "tbl_concepticoninfo_%s", h->users[u]);
        snprintf(sql, sizeof(sql), "SELECT * FROM main.\"%s\" WHERE localConceptId=?1", t);
        fw_rows(h->db, &sb, t, sql, cid);
      }
    }
    if (info && sqlite3_prepare_v2(info, "SELECT key, val FROM tbl_appinfo WHERE titleId=?1 ORDER BY key", -1, &st, NULL) == SQLITE_OK) {
      sqlite3_bind_text(st, 1, ids[i], -1, SQLITE_STATIC);
      while (sqlite3_step(st) == SQLITE_ROW) {
        const char *k = (const char *)sqlite3_column_text(st, 0), *v = (const char *)sqlite3_column_text(st, 1);
        sb_printf(&sb, "appinfo.%s=", k ? k : "NULL");
        fw_val(&sb, v);
        sb_puts(&sb, "\n");
      }
      sqlite3_finalize(st);
    }
    if (sb.oom || !sb.data) {
      sb_free(&sb);
      continue;
    }
    int slot = -1, free_slot = -1;
    for (int k = 0; k < FW_MAX; k++) {
      if (!strcmp(g_fw[k].id, ids[i])) slot = k;
      if (free_slot < 0 && !g_fw[k].id[0]) free_slot = k;
    }
    if (slot < 0) { /* the first look: only take the values */
      if (free_slot >= 0) {
        snprintf(g_fw[free_slot].id, sizeof(g_fw[free_slot].id), "%s", ids[i]);
        g_fw[free_slot].snap = sb.data;
      } else {
        sb_free(&sb);
      }
      continue;
    }
    const char *old = g_fw[slot].snap;
    if (strcmp(old, sb.data)) {
      strbuf_t out;
      sb_init(&out);
      int n = 0;
      for (const char *p = sb.data + 1; *p;) { /* changed or new values */
        const char *eq = strchr(p, '='), *e = strchr(p, '\n');
        if (!eq || !e) break;
        size_t kl = (size_t)(eq - p), nl = (size_t)(e - eq - 1), ol = 0;
        const char *ov = fw_find(old, p, kl, &ol);
        if (!ov || ol != nl || strncmp(ov, eq + 1, nl)) {
          sb_printf(&out, "%s%.*s: %.*s -> %.*s", n++ ? "; " : "", (int)kl, p, ov ? (int)ol : 6, ov ? ov : "(none)", (int)nl, eq + 1);
        }
        p = e + 1;
      }
      for (const char *p = old + 1; *p;) { /* values that are gone */
        const char *eq = strchr(p, '='), *e = strchr(p, '\n');
        if (!eq || !e) break;
        size_t kl = (size_t)(eq - p), nl = 0;
        if (!fw_find(sb.data, p, kl, &nl)) sb_printf(&out, "%s%.*s: %.*s -> (gone)", n++ ? "; " : "", (int)kl, p, (int)(e - eq - 1), eq + 1);
        p = e + 1;
      }
      if (n && out.data)
        hh_log("%s %s: %d value(s) changed since the last look (by the console or by Home Screen Manager): %s",
               with_game && i == nf - 1 ? "last played game watch" : "folder watch", ids[i], n, out.data);
      sb_free(&out);
      free(g_fw[slot].snap);
      g_fw[slot].snap = sb.data;
    } else {
      sb_free(&sb);
    }
  }
  if (info) sqlite3_close(info);
}

/* the highest folder number (HHFDnnnnn) appinfo.db has anything for, 0 if none (read-only) */
int sysredirect_appinfo_max_folder(void) {
  sqlite3 *db = open_info();
  if (!db) return 0;
  int mx = 0;
  sqlite3_stmt *st = NULL;
  if (sqlite3_prepare_v2(db, "SELECT DISTINCT titleId FROM tbl_appinfo WHERE titleId LIKE 'HHFD%'", -1, &st, NULL) == SQLITE_OK) {
    while (sqlite3_step(st) == SQLITE_ROW) {
      const char *t = (const char *)sqlite3_column_text(st, 0);
      if (t && strlen(t) == 9 && atoi(t + 4) > mx) mx = atoi(t + 4);
    }
    sqlite3_finalize(st);
  }
  sqlite3_close(db);
  return mx;
}

/* ---- "Clean up PlayStation Store background": takes the sign-in message and button off the screen behind the
 * PlayStation Store tile (NPXS40047). Writes the values a test found to do that (the ones a folder has), with the
 * tile's own sortPriority, pinned status and place left alone, so it keeps its spot in front of the folders. The tile's
 * own values are kept in <data>/redirect/NPXS40047.clean.orig (one line per value: table, column, SQL literal) and come
 * back when it is switched off. */
static const struct { const char *col, *val; } kClean[] = {
  {"hubAppUri", "NULL"}, {"pprHubAppUri", "NULL"}, {"appType", "5"}, {"appDrmType", "5"}, {"contentBadgeType", "1"},
  {"pprAttribute3", "1048576"}, {"pprAgeLevel", "'{\"default\":0}'"}, {NULL, NULL}};

/* The same clean-up works for the PlayStation Plus and Welcome tiles: their hub link (psplus:browse,
 * pshome:explorehub) is what opens the screen behind them. Each tile keeps its own file. */
static void clean_file(const char *tid, char *out, size_t n) { snprintf(out, n, "%s/%s.clean.orig", g_dir, tid); }
static const char *clean_label(const char *tid) { return !strcmp(tid, ATTR_TID) ? "store clean-up" : "tile clean-up"; }

int sysredirect_clean_on_tile(const char *tid) {
  char f[400];
  clean_file(tid, f, sizeof(f));
  return access(f, F_OK) == 0;
}
int sysredirect_clean_on(void) { return sysredirect_clean_on_tile(ATTR_TID); }
int sysredirect_clean_any(void) {
  for (int i = 0; i < NTILES; i++)
    if (sysredirect_clean_on_tile(TILES[i].id)) return 1;
  return 0;
}

/* writes the values (again); returns how many changed */
static int clean_apply(hh_t *h, const char *tid, int quiet) {
  char path[400];
  clean_file(tid, path, sizeof(path));
  if (access(path, F_OK) != 0) return 0;
  char tcid[64] = "", names[600] = "";
  text_of(h, "SELECT localConceptId FROM main.tbl_contentinfo WHERE titleId=?1", tid, tcid, sizeof(tcid));
  struct { char table[64]; const char *keycol, *key; } t[2 + 2 * HH_MAX_USERS];
  int nt = 0;
  snprintf(t[nt].table, 64, "tbl_contentinfo"), t[nt].keycol = "titleId", t[nt++].key = tid;
  if (tcid[0]) snprintf(t[nt].table, 64, "tbl_conceptmetadata"), t[nt].keycol = "localConceptId", t[nt++].key = tcid;
  for (int u = 0; u < h->nusers && u < HH_MAX_USERS; u++) {
    snprintf(t[nt].table, 64, "tbl_iconinfo_%s", h->users[u]), t[nt].keycol = "titleId", t[nt++].key = tid;
    if (tcid[0]) snprintf(t[nt].table, 64, "tbl_concepticoninfo_%s", h->users[u]), t[nt].keycol = "localConceptId", t[nt++].key = tcid;
  }
  int n = 0;
  for (int i = 0; i < nt; i++) {
    for (int c = 0; kClean[c].col; c++) {
      if (!has_col(h, t[i].table, kClean[c].col)) continue;
      char sql[400], cur[1200], want[64];
      snprintf(sql, sizeof(sql), "SELECT quote(\"%s\") FROM main.\"%s\" WHERE \"%s\"=?1", kClean[c].col, t[i].table, t[i].keycol);
      if (!text_of(h, sql, t[i].key, cur, sizeof(cur))) continue; /* no row */
      snprintf(sql, sizeof(sql), "SELECT quote(%s)", kClean[c].val);
      text_of(h, sql, NULL, want, sizeof(want));
      if (!strcmp(cur, want)) continue;
      if (!attr_kept(path, t[i].table, kClean[c].col)) {
        FILE *f = fopen(path, "a");
        if (!f) continue;
        fprintf(f, "%s\t%s\t%s\n", t[i].table, kClean[c].col, cur);
        fclose(f);
      }
      snprintf(sql, sizeof(sql), "UPDATE main.\"%s\" SET \"%s\"=%s WHERE \"%s\"=?1", t[i].table, kClean[c].col, kClean[c].val, t[i].keycol);
      int r = exec1(h->db, sql, t[i].key, NULL, NULL);
      if (r > 0) {
        n += r;
        if (!strstr(names, kClean[c].col)) {
          size_t l = strlen(names);
          snprintf(names + l, sizeof(names) - l, "%s%s", l ? ", " : "", kClean[c].col);
        }
      }
    }
  }
  if (n || !quiet)
    hh_log("%s: %s %s (%d value(s)%s%s)", clean_label(tid), tid, quiet ? "had lost some of the clean-up, written again" : "cleaned up",
           n, names[0] ? ": " : "", names);
  return n;
}

/* all 1: every value back, the file removed. all 0: every value but the hub link back (the rest stays written). */
static int clean_restore(hh_t *h, const char *tid, int all) {
  char path[400];
  clean_file(tid, path, sizeof(path));
  FILE *f = fopen(path, "r");
  if (!f) return 0;
  char line[1400], whole[1402], tcid[64] = "";
  text_of(h, "SELECT localConceptId FROM main.tbl_contentinfo WHERE titleId=?1", tid, tcid, sizeof(tcid));
  strbuf_t rest;
  sb_init(&rest);
  int n = 0, bad = 0;
  while (fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n")] = '\0';
    snprintf(whole, sizeof(whole), "%s\n", line);
    char *col = strchr(line, '\t');
    if (!col) continue;
    *col++ = '\0';
    char *val = strchr(col, '\t');
    if (!val) continue;
    *val++ = '\0';
    if (!all && !strcmp(col, "hubAppUri")) {
      sb_puts(&rest, whole);
      continue;
    }
    int by_concept = !strcmp(line, "tbl_conceptmetadata") || !strncmp(line, "tbl_concepticoninfo_", 20);
    char sql[1700];
    snprintf(sql, sizeof(sql), "UPDATE main.\"%s\" SET \"%s\"=%s WHERE \"%s\"=?1", line, col, val, by_concept ? "localConceptId" : "titleId");
    if (exec1(h->db, sql, by_concept ? tcid : tid, NULL, NULL) < 0) bad++;
    else n++;
  }
  fclose(f);
  if (!all) {
    if (!bad && !rest.oom) {
      FILE *w = fopen(path, "w");
      if (w) {
        fwrite(rest.data ? rest.data : "", 1, rest.len, w);
        fclose(w);
      }
    }
    sb_free(&rest);
    hh_log("%s: test: only the hub link, the other values are %s's own again (%d value(s)%s)", clean_label(tid), tid, n, bad ? ", some couldn't be written" : "");
    return bad ? -1 : 0;
  }
  sb_free(&rest);
  if (!bad) unlink(path);
  hh_log("%s: off, %s has its own values back (%d value(s)%s)", clean_label(tid), tid, n, bad ? ", some couldn't be written, the file is kept" : "");
  return bad ? -1 : 0;
}

int sysredirect_clean_tile(hh_t *h, const char *tid, int on) {
  if (!sysredirect_is(tid)) return -1;
  pthread_mutex_lock(&g_rd_mx);
  int rc = 0;
  if (on) {
    if (!sysredirect_clean_on_tile(tid)) {
      char path[400];
      clean_file(tid, path, sizeof(path));
      FILE *f = fopen(path, "w");
      if (!f) {
        snprintf(h->err, sizeof(h->err), "Couldn't save the tile's own values.");
        rc = -1;
      } else {
        fclose(f);
        rc = clean_apply(h, tid, 0) < 0 ? -1 : 0;
      }
    }
  } else {
    rc = clean_restore(h, tid, 1);
  }
  tile_look(h, 2);
  pthread_mutex_unlock(&g_rd_mx);
  return rc;
}
int sysredirect_clean(hh_t *h, int on) { return sysredirect_clean_tile(h, ATTR_TID, on); }

/* ---- PlayStation Plus and Welcome shown on the home screen or not, per user. The console has a row for both tiles
 * in each user's tbl_iconinfo with visible 0 when they aren't shown (no PlayStation Network sign-in); only that value
 * is changed. <data>/redirect/<tile>.show keeps one line per user HSM changed: user, the choice, the user's own value.
 * Choosing the user's own value again takes the line away. Nothing is added where a user has no row. */
#define WELCOME_TID "NPXS40063"
static int show_ok(const char *tid) { return !strcmp(tid, "NPXS40037") || !strcmp(tid, WELCOME_TID); }
static void show_file(const char *tid, char *out, size_t n) { snprintf(out, n, "%s/%s.show", g_dir, tid); }

/* the line for this user: 1 with want/orig filled, 0 none */
static int show_get(const char *tid, const char *user, int *want, int *orig) {
  char path[400], line[128];
  show_file(tid, path, sizeof(path));
  FILE *f = fopen(path, "r");
  if (!f) return 0;
  int found = 0;
  while (!found && fgets(line, sizeof(line), f)) {
    char u[HH_USER_LEN] = "";
    int w, o;
    if (sscanf(line, "%15s %d %d", u, &w, &o) == 3 && !strcmp(u, user)) found = 1, *want = w, *orig = o;
  }
  fclose(f);
  return found;
}

/* the line set (keep 1) or taken away (keep 0) */
static int show_put(const char *tid, const char *user, int keep, int want, int orig) {
  char path[400], line[128];
  strbuf_t out;
  sb_init(&out);
  show_file(tid, path, sizeof(path));
  FILE *f = fopen(path, "r");
  if (f) {
    while (fgets(line, sizeof(line), f)) {
      char u[HH_USER_LEN] = "";
      if (sscanf(line, "%15s", u) == 1 && strcmp(u, user)) sb_puts(&out, line);
    }
    fclose(f);
  }
  if (keep) sb_printf(&out, "%s\t%d\t%d\n", user, want, orig);
  int rc = 0;
  if (out.oom) rc = -1;
  else if (!out.len) unlink(path);
  else if ((f = fopen(path, "w"))) {
    fwrite(out.data, 1, out.len, f);
    fclose(f);
  } else rc = -1;
  sb_free(&out);
  return rc;
}

/* the user's visible value now: 0/1, or -1 when the user has no row for the tile */
static int visible_now(hh_t *h, const char *tid, const char *user) {
  char t[64], sql[200], v[32];
  snprintf(t, sizeof(t), "tbl_iconinfo_%s", user);
  if (!has_col(h, t, "visible")) return -1;
  snprintf(sql, sizeof(sql), "SELECT visible FROM main.\"%s\" WHERE titleId=?1", t);
  if (!text_of(h, sql, tid, v, sizeof(v))) return -1;
  return atoi(v) ? 1 : 0;
}

static int visible_set(hh_t *h, const char *tid, const char *user, int on) {
  char sql[200];
  snprintf(sql, sizeof(sql), "UPDATE main.\"tbl_iconinfo_%s\" SET visible=%d WHERE titleId=?1", user, on ? 1 : 0);
  return exec1(h->db, sql, tid, NULL, NULL);
}

static int show_wanted(const char *tid) { /* 1 when any user has it shown by HSM */
  char path[400], line[128];
  show_file(tid, path, sizeof(path));
  FILE *f = fopen(path, "r");
  if (!f) return 0;
  int any = 0;
  while (fgets(line, sizeof(line), f)) {
    char u[HH_USER_LEN];
    int w, o;
    if (sscanf(line, "%15s %d %d", u, &w, &o) == 3 && w) any = 1;
  }
  fclose(f);
  return any;
}

/* the choices written again where the console changed them; returns how many */
static int show_apply(hh_t *h, int quiet) {
  int n = 0;
  for (int i = 0; i < NTILES; i++) {
    if (!show_ok(TILES[i].id)) continue;
    for (int u = 0; u < h->nusers && u < HH_MAX_USERS; u++) {
      int want, orig, now;
      if (!show_get(TILES[i].id, h->users[u], &want, &orig)) continue;
      if ((now = visible_now(h, TILES[i].id, h->users[u])) < 0 || now == want) continue;
      if (visible_set(h, TILES[i].id, h->users[u], want) > 0) {
        n++;
        if (quiet) hh_log("tile shown: the console had changed %s for user %s to %s, written again", TILES[i].id, h->users[u], now ? "shown" : "not shown");
      }
    }
  }
  return n;
}

/* The values the Welcome Hub Activator (ghost1372, MIT) writes for the Welcome tile in tbl_contentinfo. Written only
 * while a user has the Welcome tile shown by HSM, and only where the tile has its rows; what was there first is kept in
 * <data>/redirect/NPXS40063.welcome.orig (table, column, SQL literal) and comes back when no user has it shown. */
static const struct { const char *col, *val; } kWelcome[] = {
  {"titleName", "'Welcome'"}, {"installStatus", "0"}, {"dispLocation", "147"}, {"contentStatus", "0"},
  {"viewCategory", "'game'"}, {"categoryType", "67108864"}, {"localConceptId", "'cid:local:NPXS40063'"}, {NULL, NULL}};
static void welcome_file(char *out, size_t n) { snprintf(out, n, "%s/%s.welcome.orig", g_dir, WELCOME_TID); }

static int welcome_restore(hh_t *h) {
  char path[400], line[1400];
  welcome_file(path, sizeof(path));
  FILE *f = fopen(path, "r");
  if (!f) return 0;
  int n = 0, bad = 0, left = 0;
  while (fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n")] = '\0';
    char *col = strchr(line, '\t'), *val;
    if (!col) continue;
    *col++ = '\0';
    if (!(val = strchr(col, '\t'))) continue;
    *val++ = '\0';
    /* only a value that is still the one HSM wrote goes back (a later change, e.g. a redirect's name, is left alone) */
    const char *mine = NULL;
    for (int c = 0; kWelcome[c].col; c++)
      if (!strcmp(kWelcome[c].col, col)) mine = kWelcome[c].val;
    char sql[1700], cur[1200] = "", want[64] = "";
    snprintf(sql, sizeof(sql), "SELECT quote(\"%s\") FROM main.\"%s\" WHERE titleId=?1", col, line);
    text_of(h, sql, WELCOME_TID, cur, sizeof(cur));
    if (mine) {
      snprintf(sql, sizeof(sql), "SELECT quote(%s)", mine);
      text_of(h, sql, NULL, want, sizeof(want));
    }
    if (!mine || strcmp(cur, want)) {
      left++;
      continue;
    }
    if (!strcmp(col, "titleName")) { /* a copy an older build made under a redirect's name: that name doesn't go back */
      int redir = 0;
      for (int k = 0; k < NPRESETS; k++) {
        char q[160];
        if (!PRESETS[k].tile_name) continue;
        snprintf(sql, sizeof(sql), "SELECT quote(?1)");
        q[0] = '\0';
        text_of(h, sql, PRESETS[k].tile_name, q, sizeof(q));
        if (q[0] && !strcmp(q, val)) redir = 1;
      }
      if (redir) continue;
    }
    snprintf(sql, sizeof(sql), "UPDATE main.\"%s\" SET \"%s\"=%s WHERE titleId=?1", line, col, val);
    if (exec1(h->db, sql, WELCOME_TID, NULL, NULL) < 0) bad++;
    else n++;
  }
  fclose(f);
  if (!bad) unlink(path);
  char lt[64] = "";
  if (left) snprintf(lt, sizeof(lt), ", %d changed since and left as they are", left);
  hh_log("welcome: the tile has its own values back (%d value(s)%s%s)", n, lt, bad ? ", some couldn't be written, the file is kept" : "");
  return bad ? -1 : n;
}

static int welcome_apply(hh_t *h, int quiet) {
  if (!show_wanted(WELCOME_TID)) return welcome_restore(h) > 0 ? 1 : 0;
  char v[32];
  if (!text_of(h, "SELECT 1 FROM main.tbl_contentinfo WHERE titleId=?1", WELCOME_TID, v, sizeof(v))) return 0;
  char path[400], names[300] = "";
  welcome_file(path, sizeof(path));
  int n = 0;
  state_t rs;
  int named = state_load(WELCOME_TID, &rs) == 0 && rs.name[0]; /* a redirect set the tile's name: that one stays */
  for (int c = 0; kWelcome[c].col; c++) {
    if (!has_col(h, "tbl_contentinfo", kWelcome[c].col)) continue;
    if (named && !strcmp(kWelcome[c].col, "titleName")) continue;
    char sql[300], cur[1200], want[64];
    snprintf(sql, sizeof(sql), "SELECT quote(\"%s\") FROM main.tbl_contentinfo WHERE titleId=?1", kWelcome[c].col);
    if (!text_of(h, sql, WELCOME_TID, cur, sizeof(cur))) continue;
    snprintf(sql, sizeof(sql), "SELECT quote(%s)", kWelcome[c].val);
    text_of(h, sql, NULL, want, sizeof(want));
    if (!strcmp(cur, want)) continue;
    if (!attr_kept(path, "tbl_contentinfo", kWelcome[c].col)) {
      FILE *f = fopen(path, "a");
      if (!f) continue;
      fprintf(f, "tbl_contentinfo\t%s\t%s\n", kWelcome[c].col, cur);
      fclose(f);
    }
    snprintf(sql, sizeof(sql), "UPDATE main.tbl_contentinfo SET \"%s\"=%s WHERE titleId=?1", kWelcome[c].col, kWelcome[c].val);
    if (exec1(h->db, sql, WELCOME_TID, NULL, NULL) > 0) {
      n++;
      size_t l = strlen(names);
      snprintf(names + l, sizeof(names) - l, "%s%s", l ? ", " : "", kWelcome[c].col);
    }
  }
  if (n) hh_log("welcome: %s (%d value(s): %s)", quiet ? "the console had changed the Welcome values, written again" : "the Welcome values written", n, names);
  return n;
}

/* Once at start-up: a 2.5 test build could leave the Welcome tile's name in tbl_contentinfo as the name of its earlier
 * redirect. With no redirect name and no Welcome values of HSM's on the tile, that name is set back to the tile's own
 * (the one the first user with the tile has in tbl_iconinfo). */
static void welcome_name_fix(hh_t *h) {
  state_t rs;
  char wf[400], cur[200] = "", own[200] = "", sql[200];
  welcome_file(wf, sizeof(wf));
  if ((state_load(WELCOME_TID, &rs) == 0 && rs.name[0]) || access(wf, F_OK) == 0 || h->nusers < 1) return;
  if (!text_of(h, "SELECT titleName FROM main.tbl_contentinfo WHERE titleId=?1", WELCOME_TID, cur, sizeof(cur))) return;
  for (int u = 0; u < h->nusers && u < HH_MAX_USERS && !own[0]; u++) { /* the first user that has the tile */
    snprintf(sql, sizeof(sql), "SELECT titleName FROM main.\"tbl_iconinfo_%s\" WHERE titleId=?1", h->users[u]);
    text_of(h, sql, WELCOME_TID, own, sizeof(own));
  }
  if (!own[0] || !strcmp(cur, own)) return;
  int left = 0; /* only a name from the redirect list (what such a link leaves), never another difference */
  for (int i = 0; i < NPRESETS; i++)
    if (PRESETS[i].tile_name && !strcmp(cur, PRESETS[i].tile_name)) left = 1;
  if (!left) return;
  if (exec1(h->db, "UPDATE main.tbl_contentinfo SET titleName=?2 WHERE titleId=?1", WELCOME_TID, own, NULL) > 0)
    hh_log("welcome: the tile's name in tbl_contentinfo was \"%s\" (left by an earlier redirect), set back to its own \"%s\"", cur, own);
}

/* one user's choice for PlayStation Plus or Welcome: on 1 shown, 0 not shown, -1 the user's own value back */
int sysredirect_show(hh_t *h, const char *tid, const char *user, int on, int *changed) {
  if (!show_ok(tid)) {
    snprintf(h->err, sizeof(h->err), "Only PlayStation Plus and Welcome can be shown or taken away.");
    return -1;
  }
  int u = 0;
  while (u < h->nusers && strcmp(h->users[u], user)) u++;
  if (u >= h->nusers) {
    snprintf(h->err, sizeof(h->err), "That user isn't on this console.");
    return -1;
  }
  pthread_mutex_lock(&g_rd_mx);
  int rc = 0, now = visible_now(h, tid, user), want, orig;
  int had = show_get(tid, user, &want, &orig);
  if (now < 0) {
    snprintf(h->err, sizeof(h->err), "This user has no %s tile on this console, so it can't be shown.", tid);
    rc = -1;
  } else {
    if (!had) orig = now;
    int target = on < 0 ? orig : on;
    if (target != now && visible_set(h, tid, user, target) <= 0) {
      snprintf(h->err, sizeof(h->err), "The tile couldn't be changed.");
      rc = -1;
    } else {
      /* the choice is kept even when the tile already shows it (the console may have changed it) */
      if (show_put(tid, user, target != orig, target, orig)) hh_log("tile shown: %s couldn't keep the choice for user %s", tid, user);
      if (target != now) {
        if (changed) *changed = 1;
        hh_log("tile shown: %s for user %s: %s%s", tid, user, target ? "shown" : "not shown", target == orig ? " (the user's own value)" : "");
      }
      if (!strcmp(tid, WELCOME_TID) && welcome_apply(h, 0) > 0 && changed) *changed = 1;
    }
  }
  tile_look(h, 2);
  pthread_mutex_unlock(&g_rd_mx);
  return rc;
}

/* Use the original on PS+ / Welcome: every user HSM changed gets their own value back (and Welcome its own values) */
int sysredirect_show_reset(hh_t *h, const char *tid, int *changed) {
  if (!show_ok(tid)) return 0;
  int rc = 0;
  for (int u = 0; u < h->nusers && u < HH_MAX_USERS; u++) {
    int want, orig;
    if (show_get(tid, h->users[u], &want, &orig) && sysredirect_show(h, tid, h->users[u], -1, changed)) rc = -1;
  }
  return rc;
}

int sysredirect_show_ours(const char *tid) {
  char p[400];
  if (!show_ok(tid)) return 0;
  show_file(tid, p, sizeof(p));
  return access(p, F_OK) == 0;
}

int sysredirect_show_any(void) {
  char p[400];
  for (int i = 0; i < NTILES; i++) {
    if (!show_ok(TILES[i].id)) continue;
    show_file(TILES[i].id, p, sizeof(p));
    if (access(p, F_OK) == 0) return 1;
  }
  welcome_file(p, sizeof(p));
  return access(p, F_OK) == 0;
}

/* Undo everything: every user's own value back, the Welcome values back, every clean-up off */
int sysredirect_extras_off(hh_t *h) {
  int n = 0;
  for (int i = 0; i < NTILES; i++) {
    if (sysredirect_clean_on_tile(TILES[i].id) && sysredirect_clean_tile(h, TILES[i].id, 0) == 0) n++;
    if (!show_ok(TILES[i].id)) continue;
    for (int u = 0; u < h->nusers && u < HH_MAX_USERS; u++) {
      int want, orig;
      if (show_get(TILES[i].id, h->users[u], &want, &orig) && sysredirect_show(h, TILES[i].id, h->users[u], -1, NULL) == 0) n++;
    }
  }
  pthread_mutex_lock(&g_rd_mx);
  if (welcome_restore(h) > 0) n++;
  pthread_mutex_unlock(&g_rd_mx);
  return n;
}

/* ---- Offline account activation, per user: the three registry values ProsperoMgr (GPL-3.0) writes for it: an
 * account number (the user's own when it already has one, otherwise one made from the user's name the way ProsperoMgr
 * suggests it), type "np" and flags 4098. The slot's values before are kept in <data>/redirect/account_<slot>.orig
 * (account hex, type, flags) and written back when it is switched off. A user the console activated itself has no
 * file and is left alone. */
static void account_file(int slot, char *out, size_t n) { snprintf(out, n, "%s/account_%d.orig", g_dir, slot); }

static void signin_file(int slot, char *out, size_t n, const char *what) { snprintf(out, n, "%s/signin_%d.%s", g_dir, slot, what); }
int sysredirect_signin(hh_t *h, const char *user, int on);

static void account_suggest(const char *name, unsigned char id[8]) {
  uint64_t base = 0;
  for (const unsigned char *c = (const unsigned char *)name; *c; c++) base = 0x100000001b3ULL * (base ^ *c);
  for (int i = 0; i < 8; i++) id[i] = (unsigned char)(base >> (56 - 8 * i)); /* written in the order it reads */
}

/* after a write: the values read back from the console, compared with what was written (for the log) */
static void account_readback(const char *uname, const unsigned char id[8], const char *type, int flags, char *out, size_t n) {
  unsigned char rid[8];
  char rtype[32] = "";
  int rslot = 0, rflags = 0;
  if (plat_account_get(uname, &rslot, rid, rtype, sizeof(rtype), &rflags)) snprintf(out, n, ", read back: couldn't be read");
  else if (!memcmp(rid, id, 8) && !strcmp(rtype, type) && rflags == flags) snprintf(out, n, ", read back: correct");
  else
    snprintf(out, n, ", read back: NOT what was written (account %02x%02x%02x%02x%02x%02x%02x%02x, type '%s', flags %d)", rid[0], rid[1], rid[2], rid[3], rid[4],
             rid[5], rid[6], rid[7], rtype, rflags);
}

static int id_zero(const unsigned char id[8]) {
  for (int i = 0; i < 8; i++)
    if (id[i]) return 0;
  return 1;
}

void sysredirect_accounts_json(hh_t *h, strbuf_t *sb) {
  sb_puts(sb, "[");
  for (int u = 0; u < h->nusers && u < HH_MAX_USERS; u++) {
    char uname[64] = "", type[32] = "", f[400];
    unsigned char id[8];
    int slot = 0, flags = 0;
    plat_user_name((unsigned)strtoul(h->users[u], NULL, 10), uname, sizeof(uname));
    int found = plat_account_get(uname, &slot, id, type, sizeof(type), &flags) == 0;
    if (found) account_file(slot, f, sizeof(f));
    sb_printf(sb, "%s{\"id\":\"%s\",\"name\":", u ? "," : "", h->users[u]);
    sb_json_str(sb, uname);
    int sflag = 0;
    char sf[400];
    if (found) {
      plat_reg_get_int(125874185 + (slot - 1) * 65536, &sflag); /* the sign-in flag (2 after a fake sign-in) */
      signin_file(slot, sf, sizeof(sf), "orig");
    }
    unsigned char sid[8] = {0};
    if (found) { /* the ID shown in the menu: the user's own, else the one Activate would write */
      memcpy(sid, id, 8);
      if (id_zero(sid)) account_suggest(uname, sid);
    }
    sb_printf(sb, ",\"account\":\"%02x%02x%02x%02x%02x%02x%02x%02x\"", sid[0], sid[1], sid[2], sid[3], sid[4], sid[5], sid[6], sid[7]);
    sb_printf(sb, ",\"found\":%s,\"active\":%s,\"ours\":%s,\"signedin\":%s,\"signinOurs\":%s}", found ? "true" : "false",
              found && !strcmp(type, "np") ? "true" : "false", found && access(f, F_OK) == 0 ? "true" : "false", found && sflag ? "true" : "false",
              found && access(sf, F_OK) == 0 ? "true" : "false");
  }
  sb_puts(sb, "]");
}

int sysredirect_account(hh_t *h, const char *user, int on, const char *want) {
  int u = 0;
  while (u < h->nusers && strcmp(h->users[u], user)) u++;
  char uname[64] = "", type[32] = "", f[400];
  unsigned char id[8];
  int slot = 0, flags = 0;
  if (u < h->nusers) plat_user_name((unsigned)strtoul(user, NULL, 10), uname, sizeof(uname));
  if (!uname[0] || plat_account_get(uname, &slot, id, type, sizeof(type), &flags)) {
    snprintf(h->err, sizeof(h->err), "This user's account values can't be read.");
    hh_log("account: %s (%s) can't be read", user, uname[0] ? uname : "no name");
    return -1;
  }
  account_file(slot, f, sizeof(f));
  int kept = access(f, F_OK) == 0;
  if (on) {
    if (!strcmp(type, "np")) return 0; /* already activated */
    if (!kept) {
      FILE *o = fopen(f, "w");
      if (!o) {
        snprintf(h->err, sizeof(h->err), "Couldn't save the user's own values.");
        return -1;
      }
      fprintf(o, "%02x%02x%02x%02x%02x%02x%02x%02x\t%s\t%d\n", id[0], id[1], id[2], id[3], id[4], id[5], id[6], id[7], type, flags);
      fclose(o);
    }
    unsigned char nid[8];
    memcpy(nid, id, 8);
    if (id_zero(nid)) account_suggest(uname, nid);
    if (want && *want) { /* an Account ID typed in the menu */
      if (strlen(want) != 16 || strspn(want, "0123456789abcdefABCDEF") != 16) {
        if (!kept) unlink(f);
        snprintf(h->err, sizeof(h->err), "The Account ID needs 16 characters (0-9, a-f).");
        return -1;
      }
      for (int i = 0; i < 8; i++) {
        unsigned v = 0;
        sscanf(want + 2 * i, "%2x", &v);
        nid[i] = (unsigned char)v;
      }
    }
    int rc = plat_account_set(slot, nid, "np", 4098);
    char rb[160];
    account_readback(uname, nid, "np", 4098, rb, sizeof(rb));
    hh_log("account: %s (slot %d) activated offline: %s (account %02x%02x%02x%02x%02x%02x%02x%02x, before: type '%s', flags %d)%s", uname, slot,
           rc ? "the console refused it" : "written", nid[0], nid[1], nid[2], nid[3], nid[4], nid[5], nid[6], nid[7], type, flags, rc ? "" : rb);
    if (rc) {
      if (!kept) unlink(f);
      snprintf(h->err, sizeof(h->err), "The console didn't take the new values.");
      return -1;
    }
    return 0;
  }
  if (!kept) {
    snprintf(h->err, sizeof(h->err), "This user was activated by the console itself, Home Screen Manager leaves it alone.");
    return -1;
  }
  {
    char sf[400];
    signin_file(slot, sf, sizeof(sf), "orig");
    if (access(sf, F_OK) == 0) {
      snprintf(h->err, sizeof(h->err), "Take the fake sign-in back first.");
      return -1;
    }
  }
  FILE *o = fopen(f, "r");
  char line[128] = "", hex[40] = "", otype[32] = "";
  int oflags = 0;
  if (o) {
    if (!fgets(line, sizeof(line), o)) line[0] = '\0';
    fclose(o);
  }
  unsigned char oid[8] = {0};
  char *t1 = strchr(line, '\t'), *t2 = t1 ? strchr(t1 + 1, '\t') : NULL;
  if (!t1 || !t2 || t1 - line != 16) {
    snprintf(h->err, sizeof(h->err), "The user's own values couldn't be read back.");
    return -1;
  }
  memcpy(hex, line, 16);
  snprintf(otype, sizeof(otype), "%.*s", (int)(t2 - t1 - 1), t1 + 1);
  oflags = atoi(t2 + 1);
  for (int i = 0; i < 8; i++) {
    unsigned v = 0;
    sscanf(hex + 2 * i, "%2x", &v);
    oid[i] = (unsigned char)v;
  }
  int rc = plat_account_set(slot, oid, otype, oflags);
  char rb[160];
  account_readback(uname, oid, otype, oflags, rb, sizeof(rb));
  hh_log("account: %s (slot %d) own values back: %s (account %s, type '%s', flags %d)%s", uname, slot, rc ? "the console refused it" : "written", hex, otype,
         oflags, rc ? "" : rb);
  if (rc) {
    snprintf(h->err, sizeof(h->err), "The console didn't take the user's own values back.");
    return -1;
  }
  unlink(f);
  return 0;
}

/* ---- Fake sign-in, per user: what ProsperoMgr (notmaj0r, GPL-3.0) writes for its sign-in, but only into this
 * user's own registry block (ProsperoMgr also writes the first user's block). Its two templates are filled in with the
 * user's name, account number and the console's language: config.dat and np/auth.dat go into
 * /system_data/priv/home/<user>/, the registry gets the values below, the account number and type "np". Everything
 * it changes is kept first: <data>/redirect/signin_<slot>.orig (values) and .auth / .config (the files as they were,
 * when there were any), and Use the original puts it all back. The console needs a restart for it. */
static const struct { int base; int size; int off; } kSignStr[] = {
  {125830656, 65, 0x108},  {125874188, 17, 0x1AD}, {125874183, 17, 0x177}, {125874190, 3, 0x1BE},  {125874191, 6, 0x1C1},
  {125874192, 36, 0x1C7},  {125874189, 65, 0x1100}, {125874193, 11, 0x1141}, {125874195, 65, 0x114C}, {0, 0, 0}};
static const struct { int base; int off; } kSignInt[] = {
  {125830144, 0x48}, {125831424, 0x4C}, {125831168, 0x50}, {125832960, 0x5C}, {125874194, 0x1F4}, {125874185, 0x1F8}, {125874186, 0x1FC},
  {125830912, 0xA4}, {125831936, 0xB4}, {125832704, 0xD0}, {125882625, 0xD4}, {125854723, 0xDC}, {125833216, 0xF4}, {0, 0}};
static const struct { const char *country, *lang, *locale; } kRegions[] = {
  {"jp", "ja", "ja-JP"}, {"us", "en", "en-US"}, {"fr", "fr", "fr-FR"}, {"es", "es", "es-ES"}, {"de", "de", "de-DE"}, {"it", "it", "it-IT"},
  {"nl", "nl", "nl-NL"}, {"pt", "pt", "pt-PT"}, {"ru", "ru", "ru-RU"}, {"kr", "ko", "ko-KR"}, {"tw", "zh", "zh-TW"}, {"cn", "zh", "zh-CN"},
  {"fi", "fi", "fi-FI"}, {"se", "sv", "sv-SE"}, {"dk", "da", "da-DK"}, {"no", "no", "no-NO"}, {"pl", "pl", "pl-PL"}, {"br", "pt", "pt-BR"},
  {"gb", "en", "en-GB"}, {"tr", "tr", "tr-TR"}, {"mx", "es", "es-MX"}, {"sa", "ar", "ar-SA"}, {"ca", "fr", "fr-CA"}, {"cz", "cs", "cs-CZ"},
  {"hu", "hu", "hu-HU"}, {"gr", "el", "el-GR"}, {"ro", "ro", "ro-RO"}, {"th", "th", "th-TH"}, {"vn", "vi", "vi-VN"}, {"id", "id", "id-ID"}};

static void cfg_str(unsigned char *buf, size_t off, const char *str, size_t max) { /* as ProsperoMgr's PatchStr */
  memset(buf + off, 0, max);
  size_t l = strlen(str);
  if (l > max - 1) l = max - 1;
  memcpy(buf + off, str, l);
}

static const char *priv_home(void) { const char *e = getenv("HH_PRIV_HOME"); return e && e[0] ? e : "/system_data/priv/home"; }

static int file_copy(const char *from, const char *to) {
  FILE *a = fopen(from, "rb"), *b = a ? fopen(to, "wb") : NULL;
  int ok = a && b;
  char buf[8192];
  size_t r;
  while (ok && (r = fread(buf, 1, sizeof(buf), a)) > 0) ok = fwrite(buf, 1, r, b) == r;
  if (a) fclose(a);
  if (b && fclose(b)) ok = 0;
  return ok ? 0 : -1;
}

static int file_put(const char *path, const unsigned char *data, size_t len) {
  FILE *f = fopen(path, "wb");
  if (!f) return -1;
  int ok = fwrite(data, 1, len, f) == len;
  if (fclose(f)) ok = 0;
  return ok ? 0 : -1;
}

/* a registry number added to a list for the log ("125874185, 125874188") */
static void num_add(char *buf, size_t n, int k) {
  size_t l = strlen(buf);
  if (l + 16 < n) snprintf(buf + l, n - l, "%s%d", l ? ", " : "", k);
}

int sysredirect_signin(hh_t *h, const char *user, int on) {
  int u = 0;
  while (u < h->nusers && strcmp(h->users[u], user)) u++;
  char uname[64] = "", type[32] = "", orig[400], dir[300], fa[400], fc[400], ka[400], kc[400];
  unsigned char id[8];
  int slot = 0, flags = 0;
  if (u < h->nusers) plat_user_name((unsigned)strtoul(user, NULL, 10), uname, sizeof(uname));
  if (!uname[0] || plat_account_get(uname, &slot, id, type, sizeof(type), &flags)) {
    snprintf(h->err, sizeof(h->err), "This user's account values can't be read.");
    return -1;
  }
  int off = (slot - 1) * 65536;
  snprintf(dir, sizeof(dir), "%s/%lx", priv_home(), strtoul(user, NULL, 10)); /* the user's folder: the number in hex */
  snprintf(fa, sizeof(fa), "%s/np/auth.dat", dir);
  snprintf(fc, sizeof(fc), "%s/config.dat", dir);
  signin_file(slot, orig, sizeof(orig), "orig");
  signin_file(slot, ka, sizeof(ka), "auth");
  signin_file(slot, kc, sizeof(kc), "config");
  int kept = access(orig, F_OK) == 0;
  if (on) {
    if (kept) return 0;
    if (strcmp(type, "np")) {
      snprintf(h->err, sizeof(h->err), "Activate the account first.");
      return -1;
    }
    /* keep everything it changes */
    FILE *o = fopen(orig, "w");
    if (!o) {
      snprintf(h->err, sizeof(h->err), "Couldn't save the user's own values.");
      return -1;
    }
    fprintf(o, "id\t%02x%02x%02x%02x%02x%02x%02x%02x\ntype\t%s\n", id[0], id[1], id[2], id[3], id[4], id[5], id[6], id[7], type);
    for (int i = 0; kSignStr[i].base; i++) {
      char v[80] = "";
      plat_reg_get_str(kSignStr[i].base + off, v, sizeof(v));
      fprintf(o, "s\t%d\t%s\n", kSignStr[i].base + off, v);
    }
    for (int i = 0; kSignInt[i].base; i++) {
      int v = 0;
      plat_reg_get_int(kSignInt[i].base + off, &v);
      fprintf(o, "i\t%d\t%d\n", kSignInt[i].base + off, v);
    }
    int had_a = access(fa, F_OK) == 0, had_c = access(fc, F_OK) == 0;
    fprintf(o, "f\tauth\t%d\nf\tconfig\t%d\n", had_a, had_c);
    int bad = fclose(o) != 0;
    if (!bad && had_a) bad = file_copy(fa, ka);
    if (!bad && had_c) bad = file_copy(fc, kc);
    if (bad) {
      unlink(orig), unlink(ka), unlink(kc);
      snprintf(h->err, sizeof(h->err), "Couldn't save the user's own values.");
      return -1;
    }
    /* the templates filled in, as ProsperoMgr does it */
    int lang = 1;
    if (plat_system_lang(&lang) || lang < 0 || lang >= (int)(sizeof(kRegions) / sizeof(kRegions[0]))) lang = 1;
    unsigned char cfg[sizeof(config_dat)];
    memcpy(cfg, config_dat, sizeof(cfg));
    cfg_str(cfg, 0x1BE, kRegions[lang].country, 3);
    cfg_str(cfg, 0x1C1, kRegions[lang].lang, 6);
    cfg_str(cfg, 0x1C7, kRegions[lang].locale, 36);
    cfg_str(cfg, 0x04, uname, 17);
    memcpy(cfg + 0x100, id, 8);
    cfg_str(cfg, 0x1AD, uname, 17);
    char country[3] = {0}, email[65];
    memcpy(country, cfg + 0x1BE, 2);
    if (!country[0]) country[0] = 'u', country[1] = 's';
    snprintf(email, sizeof(email), "%s@a8.%s.np.playstation.net", uname, country);
    cfg_str(cfg, 0x108, email, 65);
    cfg_str(cfg, 0x1100, email, 65);
    char npdir[320];
    snprintf(npdir, sizeof(npdir), "%s/np", dir);
    mkdir(dir, 0777);
    mkdir(npdir, 0777);
    int fbad = file_put(fa, auth_dat, sizeof(auth_dat)) || file_put(fc, cfg, sizeof(cfg));
    int rbad = 0, wrong = 0;
    char which[300] = "", diff[300] = ""; /* the registry numbers refused, and those that read back differently */
    if (!fbad) {
      for (int i = 0; kSignStr[i].base; i++) {
        if (kSignStr[i].base == 125830656 && !cfg[0x108]) continue; /* the e-mail only when there is one */
        int k = kSignStr[i].base + off;
        if (plat_reg_set_str(k, (const char *)cfg + kSignStr[i].off, (size_t)kSignStr[i].size)) rbad++, num_add(which, sizeof(which), k);
        char v[80] = "";
        plat_reg_get_str(k, v, sizeof(v));
        if (strncmp(v, (const char *)cfg + kSignStr[i].off, sizeof(v) - 1)) wrong++, num_add(diff, sizeof(diff), k);
      }
      for (int i = 0; kSignInt[i].base; i++) {
        int want, v = 0, k = kSignInt[i].base + off;
        /* the console never lets homebrew write 0x48 (FLAG_1); the sign-in works without it, so a refusal there is not an error */
        int optional = kSignInt[i].base == 125830144;
        memcpy(&want, cfg + kSignInt[i].off, 4);
        if (plat_reg_set_int(k, want) && !optional) rbad++, num_add(which, sizeof(which), k);
        plat_reg_get_int(k, &v);
        if (v != want && !optional) wrong++, num_add(diff, sizeof(diff), k);
      }
    }
    hh_log("account: %s (slot %d) fake signed in: %s%s, %d registry value(s) refused%s%s%s, read back: %s%s%s%s; the console needs a restart", uname, slot,
           fbad ? "the two files couldn't be written" : "config.dat and np/auth.dat written in ", fbad ? "" : dir, rbad,
           which[0] ? " (" : "", which, which[0] ? ")" : "",
           fbad ? "-" : wrong ? "NOT all as written" : "correct", diff[0] ? " (" : "", diff, diff[0] ? ")" : "");
    if (fbad || rbad) {
      snprintf(h->err, sizeof(h->err), "The fake sign-in didn't go through completely, see the log. Use the original puts it back.");
      return -1;
    }
    return 0;
  }
  if (!kept) return 0;
  /* own values back */
  FILE *o = fopen(orig, "r");
  if (!o) {
    snprintf(h->err, sizeof(h->err), "The user's own values couldn't be read back.");
    return -1;
  }
  char line[300], which[300] = "";
  int bad = 0, had_a = 1, had_c = 1, n = 0;
  while (fgets(line, sizeof(line), o)) {
    line[strcspn(line, "\r\n")] = '\0';
    char *t1 = strchr(line, '\t'), *t2 = t1 ? strchr(t1 + 1, '\t') : NULL;
    if (!t1) continue;
    *t1++ = '\0';
    if (t2) *t2++ = '\0';
    int r = 0, k = t2 ? atoi(t1) : 0;
    /* a refused write is fine when the value already holds what we want: a key the console won't let us set
       was never changed at sign-in either, so it is already the user's own value. */
    if (!strcmp(line, "s") && t2) {
      n++;
      if (plat_reg_set_str(k, t2, strlen(t2) + 1)) {
        char v[80] = "";
        plat_reg_get_str(k, v, sizeof(v));
        r = strncmp(v, t2, sizeof(v) - 1) != 0;
      }
    } else if (!strcmp(line, "i") && t2) {
      n++;
      if (plat_reg_set_int(k, atoi(t2))) {
        int v = 0;
        plat_reg_get_int(k, &v);
        r = v != atoi(t2);
      }
    } else if (!strcmp(line, "f") && t2) {
      *(strcmp(t1, "auth") ? &had_c : &had_a) = atoi(t2);
    }
    if (r) bad++, num_add(which, sizeof(which), k);
  }
  fclose(o);
  /* the files as they were: back, or gone when there were none */
  if (had_a ? file_copy(ka, fa) != 0 : (unlink(fa) != 0 && errno != ENOENT)) bad++, strncat(which, which[0] ? ", auth.dat" : "auth.dat", sizeof(which) - strlen(which) - 1);
  if (had_c ? file_copy(kc, fc) != 0 : (unlink(fc) != 0 && errno != ENOENT)) bad++, strncat(which, which[0] ? ", config.dat" : "config.dat", sizeof(which) - strlen(which) - 1);
  hh_log("account: %s (slot %d) fake sign-in taken back: %d registry value(s) and the two files put back%s%s%s", uname, slot, n,
         bad ? ", some couldn't be, the kept copies stay (" : "", which, bad ? ")" : "");
  if (bad) {
    snprintf(h->err, sizeof(h->err), "Some of the user's own values couldn't be put back, see the log.");
    return -1;
  }
  unlink(orig), unlink(ka), unlink(kc);
  return 0;
}

int sysredirect_accounts_off(hh_t *h) {
  int n = 0, bad = 0;
  for (int u = 0; u < h->nusers && u < HH_MAX_USERS; u++) { /* the fake sign-ins first: they sit on top of the activation */
    char uname[64] = "", type[32] = "", f[400];
    unsigned char id[8];
    int slot = 0, flags = 0;
    plat_user_name((unsigned)strtoul(h->users[u], NULL, 10), uname, sizeof(uname));
    if (plat_account_get(uname, &slot, id, type, sizeof(type), &flags)) continue;
    signin_file(slot, f, sizeof(f), "orig");
    if (access(f, F_OK) != 0) continue;
    if (sysredirect_signin(h, h->users[u], 0) == 0) n++;
    else bad++;
  }
  for (int u = 0; u < h->nusers && u < HH_MAX_USERS; u++) {
    char uname[64] = "", type[32] = "", f[400];
    unsigned char id[8];
    int slot = 0, flags = 0;
    plat_user_name((unsigned)strtoul(h->users[u], NULL, 10), uname, sizeof(uname));
    if (plat_account_get(uname, &slot, id, type, sizeof(type), &flags)) continue;
    account_file(slot, f, sizeof(f));
    if (access(f, F_OK) != 0) continue;
    if (sysredirect_account(h, h->users[u], 0, NULL) == 0) n++;
    else bad++;
  }
  return bad ? -1 : n;
}

/* a redirected tile that took the name of what it opens: its own name (for the Folders and Tiles list) */
int sysredirect_own_name(const char *tid, char *out, size_t n) {
  state_t st;
  if (!sysredirect_is(tid) || state_load(tid, &st) != 0 || !st.name[0] || !st.orig_name[0]) return 0;
  snprintf(out, n, "%s", st.orig_name);
  return 1;
}

void sysredirect_presets_json(strbuf_t *sb) {
  sb_puts(sb, "[");
  for (int i = 0; i < NPRESETS; i++) {
    if (i) sb_puts(sb, ",");
    sb_puts(sb, "{\"name\":");
    sb_json_str(sb, PRESETS[i].name);
    sb_puts(sb, ",\"url\":");
    sb_json_str(sb, PRESETS[i].url);
    sb_puts(sb, ",\"tileName\":");
    sb_json_str(sb, PRESETS[i].tile_name);
    sb_puts(sb, "}");
  }
  sb_puts(sb, "]");
}

void sysredirect_json(hh_t *h, strbuf_t *sb) {
  sb_puts(sb, "[");
  for (int i = 0; i < NTILES; i++) {
    char ppr[URL_MAX + 4], js[URL_MAX + 4];
    int hp, hj;
    int avail = read_app(h, TILES[i].id, ppr, sizeof(ppr), js, sizeof(js), &hp, &hj) == 0;
    state_t s;
    int custom = state_load(TILES[i].id, &s) == 0;
    if (i) sb_puts(sb, ",");
    sb_puts(sb, "{\"id\":");
    sb_json_str(sb, TILES[i].id);
    sb_puts(sb, ",\"name\":");
    sb_json_str(sb, TILES[i].name);
    sb_printf(sb, ",\"available\":%s,\"custom\":%s,\"url\":", avail ? "true" : "false", custom ? "true" : "false");
    sb_json_str(sb, custom ? s.url : (hp ? ppr : ""));
    sb_puts(sb, ",\"original\":");
    sb_json_str(sb, custom ? (dec(s.orig_ppr) ? dec(s.orig_ppr) : "") : "");
    char pic[400]; /* the tile shows the picture of the app it opens (main.c writes this marker) */
    snprintf(pic, sizeof(pic), "%s/%s.pic", g_dir, TILES[i].id);
    {
      char af[400], app[16] = "";
      app_file(TILES[i].id, af, sizeof(af));
      FILE *f = fopen(af, "r");
      if (f) {
        if (fgets(app, sizeof(app), f)) app[strcspn(app, "\r\n")] = '\0';
        fclose(f);
      }
      sb_printf(sb, ",\"app\":\"%s\"", hh_valid_tid(app) ? app : "");
    }
    sb_printf(sb, ",\"pic\":%s,\"clean\":%s", access(pic, F_OK) == 0 ? "true" : "false", sysredirect_clean_on_tile(TILES[i].id) ? "true" : "false");
    if (show_ok(TILES[i].id)) { /* per user: has a row, shown now, the user's own value */
      sb_printf(sb, ",\"shownOurs\":%s,\"users\":[", sysredirect_show_ours(TILES[i].id) ? "true" : "false");
      for (int u = 0; u < h->nusers && u < HH_MAX_USERS; u++) {
        char uname[64] = "";
        int now = visible_now(h, TILES[i].id, h->users[u]), want, orig;
        if (!show_get(TILES[i].id, h->users[u], &want, &orig)) orig = now;
        plat_user_name((unsigned)strtoul(h->users[u], NULL, 10), uname, sizeof(uname));
        sb_printf(sb, "%s{\"id\":\"%s\",\"name\":", u ? "," : "", h->users[u]);
        sb_json_str(sb, uname);
        sb_printf(sb, ",\"row\":%s,\"shown\":%s,\"own\":%s}", now >= 0 ? "true" : "false", now > 0 ? "true" : "false", orig > 0 ? "true" : "false");
      }
      sb_puts(sb, "]");
    }
    sb_puts(sb, "}");
  }
  sb_puts(sb, "]");
}

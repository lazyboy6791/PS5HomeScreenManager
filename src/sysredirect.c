#include "sysredirect.h"

#include <ctype.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>


#include "log.h"
#include "strbuf.h"

#define URL_MAX 400

static char g_dir[320];
static char g_appinfo[320];

static const struct {
  const char *id, *name;
} TILES[] = {{"NPXS40047", "PlayStation Store"}, {"NPXS40037", "PlayStation Plus"}, {"NPXS40063", "Welcome"}};
#define NTILES ((int)(sizeof(TILES) / sizeof(TILES[0])))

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

static int clean_apply(hh_t *h, int quiet);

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
  clean_apply(h, 1); /* the Store clean-up, if it is on */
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
  pthread_mutex_unlock(&g_rd_mx);
  return rc;
}

int sysredirect_reset(hh_t *h, const char *tid, char *err, size_t errsz) {
  pthread_mutex_lock(&g_rd_mx);
  int rc = reset_unlocked(h, tid, err, errsz);
  pthread_mutex_unlock(&g_rd_mx);
  return rc;
}

/* the Store clean-up written again if the console took it away (during and right after a folder install) */
int sysredirect_clean_keep(hh_t *h) {
  if (!sysredirect_clean_on()) return 0;
  pthread_mutex_lock(&g_rd_mx);
  int n = clean_apply(h, 1);
  pthread_mutex_unlock(&g_rd_mx);
  return n;
}

int sysredirect_startup(hh_t *h) {
  pthread_mutex_lock(&g_rd_mx);
  int n = links_check(h);
  n += reapply_unlocked(h);
  pthread_mutex_unlock(&g_rd_mx);
  return n;
}

int sysredirect_reapply(hh_t *h) {
  pthread_mutex_lock(&g_rd_mx);
  int n = reapply_unlocked(h);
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

static void clean_file(char *out, size_t n) { snprintf(out, n, "%s/%s.clean.orig", g_dir, ATTR_TID); }

int sysredirect_clean_on(void) {
  char f[400];
  clean_file(f, sizeof(f));
  return access(f, F_OK) == 0;
}

/* writes the values (again); returns how many changed */
static int clean_apply(hh_t *h, int quiet) {
  char path[400];
  clean_file(path, sizeof(path));
  if (access(path, F_OK) != 0) return 0;
  char tcid[64] = "", names[600] = "";
  text_of(h, "SELECT localConceptId FROM main.tbl_contentinfo WHERE titleId=?1", ATTR_TID, tcid, sizeof(tcid));
  struct { char table[64]; const char *keycol, *key; } t[2 + 2 * HH_MAX_USERS];
  int nt = 0;
  snprintf(t[nt].table, 64, "tbl_contentinfo"), t[nt].keycol = "titleId", t[nt++].key = ATTR_TID;
  if (tcid[0]) snprintf(t[nt].table, 64, "tbl_conceptmetadata"), t[nt].keycol = "localConceptId", t[nt++].key = tcid;
  for (int u = 0; u < h->nusers && u < HH_MAX_USERS; u++) {
    snprintf(t[nt].table, 64, "tbl_iconinfo_%s", h->users[u]), t[nt].keycol = "titleId", t[nt++].key = ATTR_TID;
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
    hh_log("store clean-up: %s %s (%d value(s)%s%s)", ATTR_TID, quiet ? "had lost some of the clean-up, written again" : "cleaned up",
           n, names[0] ? ": " : "", names);
  return n;
}

/* all 1: every value back, the file removed. all 0: every value but the hub link back (the rest stays written). */
static int clean_restore(hh_t *h, int all) {
  char path[400];
  clean_file(path, sizeof(path));
  FILE *f = fopen(path, "r");
  if (!f) return 0;
  char line[1400], whole[1402], tcid[64] = "";
  text_of(h, "SELECT localConceptId FROM main.tbl_contentinfo WHERE titleId=?1", ATTR_TID, tcid, sizeof(tcid));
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
    if (exec1(h->db, sql, by_concept ? tcid : ATTR_TID, NULL, NULL) < 0) bad++;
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
    hh_log("store clean-up: test: only the hub link, the other values are %s's own again (%d value(s)%s)", ATTR_TID, n, bad ? ", some couldn't be written" : "");
    return bad ? -1 : 0;
  }
  sb_free(&rest);
  if (!bad) unlink(path);
  hh_log("store clean-up: off, %s has its own values back (%d value(s)%s)", ATTR_TID, n, bad ? ", some couldn't be written, the file is kept" : "");
  return bad ? -1 : 0;
}

int sysredirect_clean(hh_t *h, int on) {
  pthread_mutex_lock(&g_rd_mx);
  int rc = 0;
  if (on) {
    if (!sysredirect_clean_on()) {
      char path[400];
      clean_file(path, sizeof(path));
      FILE *f = fopen(path, "w");
      if (!f) {
        snprintf(h->err, sizeof(h->err), "Couldn't save the tile's own values.");
        rc = -1;
      } else {
        fclose(f);
        rc = clean_apply(h, 0) < 0 ? -1 : 0;
      }
    }
  } else {
    rc = clean_restore(h, 1);
  }
  pthread_mutex_unlock(&g_rd_mx);
  return rc;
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
    sb_printf(sb, ",\"pic\":%s,\"clean\":%s}", access(pic, F_OK) == 0 ? "true" : "false",
              !strcmp(TILES[i].id, ATTR_TID) && sysredirect_clean_on() ? "true" : "false");
  }
  sb_puts(sb, "]");
}

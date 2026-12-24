/* Where a system tile opens (PlayStation Store, PlayStation Plus, Welcome).
 *
 * A tile's launch link is a "deeplink": tbl_contentinfo.pprDeeplinkUri and the DEEPLINK_URI entry inside its
 * AppInfoJson in app.db, and a DEEPLINK_URI row in appinfo.db (tbl_appinfo). Changing those makes the tile open
 * something else (a web page, or another part of the console). The idea and the database layout come from
 * JailbreakStore by maj0r (MIT licence), which does this for the Store tile with one fixed link.
 * What a tile held before is saved in <data>/redirect/<id>.txt the first time it is changed, so it can be put back. */
#pragma once

#include <stddef.h>

#include "hider.h"
#include "strbuf.h"

void sysredirect_init(const char *data_dir, const char *appinfo_db_path);
/* test: the Games tab folder tiles get a hub link, to show the folder's name under the row: 1 game hub, 2 media hub,
 * 0 their own back. _on says which (0 off). */
int  sysredirect_hub_test(hh_t *h, int mode);
int  sysredirect_hub_test_on(void);
int  sysredirect_appinfo_forget(const char *tid); /* a removed folder tile (HHFD...) out of appinfo.db too */
int  sysredirect_hub_now(hh_t *h); /* right after a folder install: the media hub link at once */
/* log: which values of the Games tab folders changed since the last look (read-only) */
void sysredirect_folder_watch(hh_t *h);
int  sysredirect_appinfo_max_folder(void); /* highest HHFD number appinfo.db has anything for */
/* "Clean up Playstation Store background": the sign-in message and button off the screen behind the Store tile */
int  sysredirect_clean(hh_t *h, int on);
int  sysredirect_clean_on(void);
int  sysredirect_clean_tile(hh_t *h, const char *tid, int on); /* the same clean-up for PS+ and Welcome */
int  sysredirect_clean_on_tile(const char *tid);
int  sysredirect_clean_any(void);
int  sysredirect_show(hh_t *h, const char *tid, const char *user, int on, int *changed); /* PS+ / Welcome per user: 1, 0, -1 own value */
int  sysredirect_show_any(void);
int  sysredirect_show_reset(hh_t *h, const char *tid, int *changed); /* Use the original: every user's own value back */
int  sysredirect_show_ours(const char *tid);
int  sysredirect_extras_off(hh_t *h); /* undo everything: shown tiles, Welcome values, clean-ups */
void sysredirect_accounts_json(hh_t *h, strbuf_t *sb);
int  sysredirect_account(hh_t *h, const char *user, int on, const char *id); /* id: an Account ID typed in the menu (16 hex), or NULL */ /* offline activation on (1) or the user's own values back (0) */
int  sysredirect_accounts_off(hh_t *h);
int  sysredirect_signin(hh_t *h, const char *user, int on); /* fake sign-in on (1) or the user's own values back (0) */
int  sysredirect_is(const char *tid); /* 1 for a tile whose link can be changed */
int  sysredirect_custom(const char *tid);
int  sysredirect_own_name(const char *tid, char *out, size_t n); /* redirected with a name: the tile's own name */
int  sysredirect_custom_ids(char (*ids)[16], int max);
/* [{"id":..,"name":..,"available":..,"custom":..,"url":..,"original":..}, ...] */
void sysredirect_json(hh_t *h, strbuf_t *sb);
/* url must look like "scheme:..." (up to 400 characters). 0 on success, else err says why. */
int  sysredirect_set(hh_t *h, const char *tid, const char *url, const char *name, char *err, size_t errsz);
int  sysredirect_reset(hh_t *h, const char *tid, char *err, size_t errsz);
/* At start-up: puts our link back on a tile the console has changed. Returns how many were put back. */
int  sysredirect_reapply(hh_t *h);
int  sysredirect_clean_keep(hh_t *h); /* the Store clean-up again if it was taken away; how many values were written */
int  sysredirect_startup(hh_t *h); /* the same, plus a link the console changed while HSM wasn't running is written again */
/* Moves a folder tile's own link (http://127.0.0.1:<port>/...) to url. 1 changed, 0 nothing to do, -1 failed. */
int  sysredirect_relink(hh_t *h, const char *tid, const char *url);
/* [{"name":..,"url":..}, ...] the links offered in the menu list */
void sysredirect_presets_json(strbuf_t *sb);

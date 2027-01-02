/* The system font: the console's SST font files (/preinst/common/font) can be replaced by a font from the list built into
 * Home Screen Manager or by one of the user's own (.ttf, .otf). The originals are copied to the data folder first and
 * can be put back at any time. The drive is read-only; it is made writable only while the files are replaced. */
#pragma once

#include <stddef.h>

#include "strbuf.h"

#define FONT_MAX_BYTES (6u * 1024 * 1024)
#define FONT_MAX_CUSTOM 30

void font_init(const char *data_dir);
/* {"ok":true,"available":..,"current":"..","backup":..,"builtin":[..],"custom":[..]} */
void font_list_json(strbuf_t *sb);
/* The font for an id ("<builtin id>" or "custom:<file name>") for the preview. *owned: 1 if the caller must free *buf. 0 on success. */
int  font_load(const char *id, const unsigned char **buf, size_t *len, int *owned);
/* Puts the font in place of the four SST files. 0 on success, otherwise err says why and nothing is left half done. */
int  font_apply(const char *id, char *err, size_t errsz);
/* Puts the console's own fonts back from the copies. 0 on success. */
int  font_restore(char *err, size_t errsz);
/* 1 if a font of ours is in place (so there is something to put back), otherwise 0. */
int  font_changed(void);
/* Keeps one of the user's own fonts (checked first). 0 on success. */
int  font_custom_add(const char *name, const unsigned char *data, size_t len, char *err, size_t errsz);
int  font_custom_remove(const char *name, char *err, size_t errsz);
/* 0 if data looks like a usable font file, otherwise why not. */
int  font_check(const unsigned char *data, size_t len, char *why, size_t whysz);
/* Called after the home screen was restarted (old_pid is the process that was ended). While a font change has not been
 * seen to work, the home screen is watched for 30 seconds: when it starts 3 times or more, or is gone for 15 seconds, the
 * console's own fonts are put back. */
void font_shell_restarted(int old_pid);
int  font_change_pending(void); /* a new font waits for the home screen restart that shows it */
/* "" or the reason the fonts were put back by themselves (shown in the menu until the next font change) */
void font_auto_note(char *out, size_t n);
/* The system software version now (like 13.60), so a copy of the console's fonts made on another version is not put back blindly. */
void font_set_fw(const char *fw);

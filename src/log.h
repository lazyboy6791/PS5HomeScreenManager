/* Small on-disk log (/data/homescreenmanager/log.txt) shown in Diagnostics, so
 * problems on the console can be reported without a debugger. */
#pragma once

#include <stddef.h>

#include "strbuf.h"

void hh_log_init(const char *path);
void hh_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
/* Appends the last max_bytes of the log. */
void hh_log_tail(strbuf_t *sb, size_t max_bytes);
/* An account ID as it goes into the log: only its last 4 digits ("account ...a1b2"), or "no account ID". */
void hh_account_str(char *out, size_t n, const unsigned char id[8]);
/* Hides profile names and full account IDs in log text written by 2.5 and earlier (in place, the text only gets
 * shorter): the same form the account lines have now. */
void hh_log_mask(char *s);
/* Start-up: the same for the log file and log.old on the console. Returns how many lines were changed. */
int hh_log_clean_files(void);

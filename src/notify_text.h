#pragma once
/* The notifications HSM shows on the console, in the language of the menu.
 * nt("English text") gives the text in the language set with nt_set_lang();
 * a text the table doesn't have comes back as it is (English). */

void nt_set_lang(const char *code); /* "en", "de", "fr", "es", "pt", "it", "tr" */
const char *nt(const char *en) __attribute__((format_arg(1)));

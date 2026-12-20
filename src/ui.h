/*
 * ui.h - terminal colors, status messages and interactive menu for larpguess
 *
 * This file is under the same license as the rest of the project.
 */
#ifndef _LARPGUESS_UI_H
#define _LARPGUESS_UI_H

#include <stdio.h>
#include <stddef.h>

enum { UI_COLOR_AUTO = 0, UI_COLOR_ALWAYS, UI_COLOR_NEVER };

/* Select when colors are used. Returns -1 for an unknown name. */
int  ui_parse_mode(const char *name);
void ui_set_mode(int mode);

/*
 * printf-like output with inline style tags:
 *   {b} bold  {dim} dim  {red} {grn} {yel} {blu} {mag} {cyn}  {/} reset
 * Tags are dropped when the destination is not a color terminal
 * (or when NO_COLOR is set / --color=never is given), so plain output
 * stays byte-for-byte identical for scripts.
 */
void ui_print(FILE *f, const char *fmt, ...)
	__attribute__((format(printf, 2, 3)));

/* Prefixed status lines on stderr. */
void ui_info(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void ui_ok(const char *fmt, ...)   __attribute__((format(printf, 1, 2)));
void ui_warn(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void ui_err(const char *fmt, ...)  __attribute__((format(printf, 1, 2)));

void ui_banner(FILE *f);

/* Interactive prompts. Return 0 on success, -1 on EOF. */
int  ui_prompt(const char *label, const char *def, char *buf, size_t n);
int  ui_prompt_secret(const char *label, char *buf, size_t n);
int  ui_confirm(const char *label, int def);

/* Show help; provided by larpguess.c */
void print_help(FILE *f, const char *progname);

/*
 * Interactive menu. Returns when the user quits; if the user picks an
 * action the program is replaced by itself with the right arguments
 * (the passphrase is handed over via LARPGUESS_KEY, not argv).
 */
void menu_run(const char *self);

#endif /* _LARPGUESS_UI_H */

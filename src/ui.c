/*
 * ui.c - terminal colors, status messages and interactive menu for larpguess
 *
 * This file is under the same license as the rest of the project.
 */
#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <errno.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <termios.h>

#include "ui.h"

static int color_mode = UI_COLOR_AUTO;

static const struct {
	const char *tag;
	const char *code;
} styles[] = {
	{ "/",   "\033[0m"  },
	{ "b",   "\033[1m"  },
	{ "dim", "\033[2m"  },
	{ "red", "\033[31m" },
	{ "grn", "\033[32m" },
	{ "yel", "\033[33m" },
	{ "blu", "\033[34m" },
	{ "mag", "\033[35m" },
	{ "cyn", "\033[36m" },
};

int
ui_parse_mode(const char *name)
{
	if (name == NULL || !strcmp(name, "always") || !strcmp(name, "yes") ||
	    !strcmp(name, "on"))
		return UI_COLOR_ALWAYS;
	if (!strcmp(name, "never") || !strcmp(name, "no") || !strcmp(name, "off"))
		return UI_COLOR_NEVER;
	if (!strcmp(name, "auto"))
		return UI_COLOR_AUTO;
	return -1;
}

void
ui_set_mode(int mode)
{
	color_mode = mode;
}

static int
use_color(FILE *f)
{
	const char *term;

	if (color_mode == UI_COLOR_ALWAYS)
		return 1;
	if (color_mode == UI_COLOR_NEVER)
		return 0;
	if (getenv("NO_COLOR") != NULL && *getenv("NO_COLOR") != '\0')
		return 0;
	term = getenv("TERM");
	if (term != NULL && !strcmp(term, "dumb"))
		return 0;
	return isatty(fileno(f));
}

/* Expand {tag} markup in fmt into out. */
static void
expand(const char *fmt, int color, char *out, size_t n)
{
	size_t o = 0;

	while (*fmt && o + 16 < n) {
		if (*fmt == '{') {
			const char *end = strchr(fmt, '}');
			size_t i, len = end ? (size_t)(end - fmt - 1) : 0;
			int found = 0;

			if (end != NULL && len > 0 && len <= 3) {
				for (i = 0; i < sizeof(styles) / sizeof(styles[0]); i++) {
					if (strlen(styles[i].tag) == len &&
					    !strncmp(fmt + 1, styles[i].tag, len)) {
						if (color) {
							size_t cl = strlen(styles[i].code);
							memcpy(out + o, styles[i].code, cl);
							o += cl;
						}
						fmt = end + 1;
						found = 1;
						break;
					}
				}
			}
			if (found)
				continue;
		}
		out[o++] = *fmt++;
	}
	out[o] = '\0';
}

static void
vprint(FILE *f, const char *prefix, const char *fmt, va_list ap)
{
	char tmpl[1024], buf[1024];
	int saved_errno = errno;
	int color = use_color(f);

	snprintf(tmpl, sizeof(tmpl), "%s%s", prefix, fmt);
	expand(tmpl, color, buf, sizeof(buf));
	errno = saved_errno;	/* keep perror() after ui_err() meaningful */
	vfprintf(f, buf, ap);
}

void
ui_print(FILE *f, const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vprint(f, "", fmt, ap);
	va_end(ap);
}

void
ui_info(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vprint(stderr, "{cyn}[*]{/} ", fmt, ap);
	va_end(ap);
}

void
ui_ok(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vprint(stderr, "{grn}[+]{/} ", fmt, ap);
	va_end(ap);
}

void
ui_warn(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vprint(stderr, "{yel}[!]{/} ", fmt, ap);
	va_end(ap);
}

void
ui_err(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vprint(stderr, "{red}[x]{/} ", fmt, ap);
	va_end(ap);
}

void
ui_banner(FILE *f)
{
	ui_print(f, "\n");
	ui_print(f, "  {mag}{b}╦  ╔═╗╦═╗╔═╗{/}{cyn}{b}╔═╗╦ ╦╔═╗╔═╗╔═╗{/}\n");
	ui_print(f, "  {mag}{b}║  ╠═╣╠╦╝╠═╝{/}{cyn}{b}║ ╦║ ║║╣ ╚═╗╚═╗{/}\n");
	ui_print(f, "  {mag}{b}╩═╝╩ ╩╩╚═╩  {/}{cyn}{b}╚═╝╚═╝╚═╝╚═╝╚═╝{/}\n");
	ui_print(f, "  {dim}universal steganography tool{/}\n\n");
}

/* ------------------------------------------------------------------ */
/* Prompts                                                              */
/* ------------------------------------------------------------------ */

static void
chomp(char *s)
{
	size_t l = strlen(s);

	while (l > 0 && (s[l - 1] == '\n' || s[l - 1] == '\r'))
		s[--l] = '\0';
}

int
ui_prompt(const char *label, const char *def, char *buf, size_t n)
{
	if (def != NULL && *def)
		ui_print(stderr, "  {cyn}?{/} %s {dim}[%s]{/}: ", label, def);
	else
		ui_print(stderr, "  {cyn}?{/} %s: ", label);
	fflush(stderr);

	if (fgets(buf, (int)n, stdin) == NULL)
		return -1;
	chomp(buf);
	if (buf[0] == '\0' && def != NULL)
		snprintf(buf, n, "%s", def);
	return 0;
}

int
ui_prompt_secret(const char *label, char *buf, size_t n)
{
	struct termios old, noecho;
	int have_tty = isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &old) == 0;
	int r;

	ui_print(stderr, "  {cyn}?{/} %s {dim}(hidden){/}: ", label);
	fflush(stderr);

	if (have_tty) {
		noecho = old;
		noecho.c_lflag &= ~(tcflag_t)ECHO;
		tcsetattr(STDIN_FILENO, TCSAFLUSH, &noecho);
	}
	r = fgets(buf, (int)n, stdin) == NULL ? -1 : 0;
	if (have_tty) {
		tcsetattr(STDIN_FILENO, TCSAFLUSH, &old);
		fputc('\n', stderr);
	}
	if (r == 0)
		chomp(buf);
	return r;
}

int
ui_confirm(const char *label, int def)
{
	char buf[16];

	ui_print(stderr, "  {cyn}?{/} %s {dim}[%s]{/}: ", label,
	    def ? "Y/n" : "y/N");
	fflush(stderr);
	if (fgets(buf, sizeof(buf), stdin) == NULL)
		return def;
	if (buf[0] == 'y' || buf[0] == 'Y')
		return 1;
	if (buf[0] == 'n' || buf[0] == 'N')
		return 0;
	return def;
}

/* ------------------------------------------------------------------ */
/* Interactive menu                                                     */
/* ------------------------------------------------------------------ */

static const char *
file_ext(const char *path)
{
	const char *dot = strrchr(path, '.');
	const char *slash = strrchr(path, '/');

	if (dot == NULL || (slash != NULL && dot < slash))
		return "";
	return dot;
}

static void
launch(const char *self, char **argv)
{
	ui_print(stderr, "\n");
	execvp(self, argv);
	ui_err("could not run %s\n", self);
	perror("execvp");
}

static void
menu_embed(const char *self)
{
	char cover[1024], out[1024], msg[1024], key[256], def[1100];
	char *argv[10];
	int n = 0, ecc;

	ui_print(stderr, "\n  {b}Embed a message{/}\n\n");
	if (ui_prompt("Cover image (.jpg/.ppm/.pnm)", NULL, cover, sizeof(cover)) ||
	    cover[0] == '\0')
		return;
	if (ui_prompt("Message file to hide", NULL, msg, sizeof(msg)) ||
	    msg[0] == '\0')
		return;
	snprintf(def, sizeof(def), "larp-out%s", file_ext(cover));
	if (ui_prompt("Output image", def, out, sizeof(out)))
		return;
	if (ui_prompt_secret("Passphrase (Enter = default key)", key, sizeof(key)))
		return;
	ecc = ui_confirm("Use error-correcting encoding?", 0);

	if (key[0] != '\0')
		setenv("LARPGUESS_KEY", key, 1);

	argv[n++] = (char *)self;
	argv[n++] = "-d";
	argv[n++] = msg;
	if (ecc)
		argv[n++] = "-e";
	argv[n++] = cover;
	argv[n++] = out;
	argv[n] = NULL;
	launch(self, argv);
}

static void
menu_extract(const char *self)
{
	char stego[1024], out[1024], key[256];
	char *argv[8];
	int n = 0, ecc;

	ui_print(stderr, "\n  {b}Extract a message{/}\n\n");
	if (ui_prompt("Image with hidden data", NULL, stego, sizeof(stego)) ||
	    stego[0] == '\0')
		return;
	if (ui_prompt("Write message to", "message.out", out, sizeof(out)))
		return;
	if (ui_prompt_secret("Passphrase (Enter = default key)", key, sizeof(key)))
		return;
	ecc = ui_confirm("Was error-correcting encoding used?", 0);

	if (key[0] != '\0')
		setenv("LARPGUESS_KEY", key, 1);

	argv[n++] = (char *)self;
	argv[n++] = "-r";
	if (ecc)
		argv[n++] = "-e";
	argv[n++] = stego;
	argv[n++] = out;
	argv[n] = NULL;
	launch(self, argv);
}

void
menu_run(const char *self)
{
	char choice[16];

	for (;;) {
		ui_banner(stderr);
		ui_print(stderr, "  {mag}{b}1{/}  Embed      {dim}hide a message in an image{/}\n");
		ui_print(stderr, "  {mag}{b}2{/}  Extract    {dim}recover a hidden message{/}\n");
		ui_print(stderr, "  {mag}{b}3{/}  Help       {dim}all options and examples{/}\n");
		ui_print(stderr, "  {mag}{b}q{/}  Quit\n\n");
		ui_print(stderr, "  {cyn}›{/} ");
		fflush(stderr);

		if (fgets(choice, sizeof(choice), stdin) == NULL)
			return;
		switch (choice[0]) {
		case '1':
			menu_embed(self);
			break;
		case '2':
			menu_extract(self);
			break;
		case '3':
			print_help(stderr, self);
			break;
		case 'q':
		case 'Q':
			return;
		default:
			ui_warn("pick 1, 2, 3 or q\n");
		}
	}
}

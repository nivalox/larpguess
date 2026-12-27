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
#include <time.h>

#include "compat.h"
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
	return lg_tty_color(lg_fileno(f));
}

static const char *holiday_today(const char **color);

/* During a holiday the accent color ({cyn}) becomes the holiday's color. */
static const char *
season_code(size_t i)
{
	static int checked;
	static const char *accent;
	size_t j;

	if (strcmp(styles[i].tag, "cyn") != 0)
		return styles[i].code;
	if (!checked) {
		const char *tag = NULL;

		checked = 1;
		if (holiday_today(&tag) != NULL)
			for (j = 0; j < sizeof(styles) / sizeof(styles[0]); j++)
				if (strcmp(styles[j].tag, tag) == 0)
					accent = styles[j].code;
	}
	return accent != NULL ? accent : styles[i].code;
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
							const char *code = season_code(i);
							size_t cl = strlen(code);
							memcpy(out + o, code, cl);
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

/*
 * Holiday themes for the banner: on from 3 days before to 3 days after the day,
 * by the local clock. LARPGUESS_DATE=YYYY-MM-DD previews another date.
 */
static long
day_number(int y, int m, int d)
{
	/* days since a fixed origin, Gregorian calendar */
	if (m < 3) {
		y--;
		m += 12;
	}
	return 365L * y + y / 4 - y / 100 + y / 400 + (153 * (m - 3) + 2) / 5 + d;
}

static const char *
holiday_today(const char **color)
{
	static const struct { const char *greet, *color; int m, d; } list[] = {
		{ "Happy New Year!", "yel", 1, 1 },
		{ "Happy Valentine's Day!", "mag", 2, 14 },
		{ "Happy Easter!", "cyn", 0, 0 },
		{ "Happy Halloween!", "yel", 10, 31 },
		{ "Happy Thanksgiving!", "red", 11, 0 },
		{ "Merry Christmas!", "grn", 12, 25 },
	};
	const char *off = getenv("LARPGUESS_NO_HOLIDAY");
	const char *env = getenv("LARPGUESS_DATE");
	time_t now = time(NULL);
	struct tm *tm = localtime(&now);
	int y, m, d, v;
	size_t i;

	if (off != NULL && *off != '\0')	/* LARPGUESS_NO_HOLIDAY=1: no greeting */
		return NULL;
	if (env == NULL || sscanf(env, "%d-%d-%d", &y, &m, &d) != 3) {
		if (tm == NULL)
			return NULL;
		y = tm->tm_year + 1900;
		m = tm->tm_mon + 1;
		d = tm->tm_mday;
	}
	for (v = y - 1; v <= y + 1; v++) {
		for (i = 0; i < sizeof(list) / sizeof(list[0]); i++) {
			int hm = list[i].m, hd = list[i].d;
			long diff;

			if (hm == 0) {		/* Easter Sunday */
				int a = v % 19, b = v / 100, c = v % 100;
				int h = (19 * a + b - b / 4 -
				    (b - (b + 8) / 25 + 1) / 3 + 15) % 30;
				int l = (32 + 2 * (b % 4) + 2 * (c / 4) - h -
				    c % 4) % 7;
				int n = h + l - 7 * ((a + 11 * h + 22 * l) / 451)
				    + 114;
				hm = n / 31;
				hd = n % 31 + 1;
			} else if (hd == 0) {	/* 4th Thursday of November */
				/* day_number() % 7: 1 is Thursday */
				hd = 22 + (int)((8 - day_number(v, 11, 1) % 7) % 7);
			}
			diff = day_number(y, m, d) - day_number(v, hm, hd);
			if (diff >= -3 && diff <= 3) {
				*color = list[i].color;
				return list[i].greet;
			}
		}
	}
	return NULL;
}

static void
banner_art(FILE *f)
{
	static const char *const art[] = {
		"         ##########",
		"     ##################",
		"  ########################",
		" ##########################",
		"##..####################..##",
		"##.....##############.....##",
		"##..@....##########....@..##",
		"##..@@@@...######...@@@@..##",
		"##...@@@@..######..@@@@...##",
		"###.........####.........###",
		"############################",
		" ##########@@@@@@##########",
		"  #########@@@@@@#########",
		"   ##########@@@#########",
		"     #######@@@########",
		"        ############",
	};
	const char *color = "blu";
	const char *greet = holiday_today(&color);
	char line[128];
	size_t i;

	if (greet != NULL && strcmp(greet, "Merry Christmas!") == 0) {
		/* docs/assets/larpmas.png */
		ui_print(f, "  {red}           .#######.{/}\n");
		ui_print(f, "  {red}        .############.{/}\n");
		ui_print(f, "  {red}      .################.{/}\n");
		ui_print(f, "  {red}     ##############  \\###.{/}\n");
		ui_print(f, "     .=================.  (  ){/}\n");
		ui_print(f, "    (===================)  ''{/}\n");
		ui_print(f, "   {/}{blu}##########################{/}\n");
		ui_print(f, "  {/}{blu}##{/}..{/}{blu}####################{/}..{/}{blu}##{/}\n");
		ui_print(f, "  {/}{blu}##{/}.....{/}{blu}##############{/}.....{/}{blu}##{/}\n");
		ui_print(f, "  {/}{blu}##{/}..{/}{dim}@{/}....{/}{blu}##########{/}....{/}{dim}@{/}..{/}{blu}##{/}\n");
		ui_print(f, "  {/}{blu}##{/}..{/}{dim}@@@@{/}...{/}{blu}######{/}...{/}{dim}@@@@{/}..{/}{blu}##{/}\n");
		ui_print(f, "  {/}{blu}##{/}...{/}{dim}@@@@{/}..{/}{blu}######{/}..{/}{dim}@@@@{/}...{/}{blu}##{/}\n");
		ui_print(f, "  {/}{blu}###{/}.........{/}{blu}####{/}.........{/}{blu}###{/} {red}  .==.{/}\n");
		ui_print(f, "  {/}{blu}############################{/}  //  \\\\{/}\n");
		ui_print(f, "   {/}{blu}##########{/}{dim}@@@@@@{/}{blu}##########{/}  {red} '   //{/}\n");
		ui_print(f, "    {/}{blu}#########{/}{dim}@@@@@@{/}{blu}#########{/}       //{/}\n");
		ui_print(f, "     {/}{blu}##########{/}{dim}@@@{/}{blu}#########{/}    {red}   //{/}\n");
		ui_print(f, "       {/}{blu}#######{/}{dim}@@@{/}{blu}########{/}        //{/}\n");
		ui_print(f, "          {/}{blu}############{/}         {red} //{/}\n");
	} else {
		/* color tags are expanded from the format, so put the color in it */
		snprintf(line, sizeof(line), "  {%s}%%s{/}\n", color);
		for (i = 0; i < sizeof(art) / sizeof(art[0]); i++)
			ui_print(f, line, art[i]);
	}
	if (greet != NULL) {
		snprintf(line, sizeof(line), "  {%s}*  %%s  *{/}\n", color);
		ui_print(f, line, greet);
	}
}

void
ui_banner(FILE *f)
{
	ui_print(f, "\n");
	ui_print(f, "  {mag}{b}╦  ╔═╗╦═╗╔═╗{/}{cyn}{b}╔═╗╦ ╦╔═╗╔═╗╔═╗{/}\n");
	ui_print(f, "  {mag}{b}║  ╠═╣╠╦╝╠═╝{/}{cyn}{b}║ ╦║ ║║╣ ╚═╗╚═╗{/}\n");
	ui_print(f, "  {mag}{b}╩═╝╩ ╩╩╚═╩  {/}{cyn}{b}╚═╝╚═╝╚═╝╚═╝╚═╝{/}\n");
	banner_art(f);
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
	int have_tty;
	int r;

	ui_print(stderr, "  {cyn}?{/} %s {dim}(hidden){/}: ", label);
	fflush(stderr);

	have_tty = lg_echo_off();
	r = fgets(buf, (int)n, stdin) == NULL ? -1 : 0;
	if (have_tty) {
		lg_echo_restore();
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

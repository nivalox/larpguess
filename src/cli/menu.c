/* The interactive menu. It asks questions, then runs larpguess again with
 * the matching command. */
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
#include "help.h"		/* print_version */

/* ------------------------------------------------------------------ */
/* Interactive menu                                                     */
/* ------------------------------------------------------------------ */

static const char *
file_ext(const char *path)
{
	const char *dot = strrchr(path, '.');

	if (dot == NULL || dot < lg_basename(path))
		return "";
	return dot;
}

static void
launch(const char *self, char **argv)
{
	ui_print(stderr, "\n");
	lg_exec(self, argv);
	ui_err("could not run %s\n", self);
	perror("exec");
}

static void
menu_embed(const char *self)
{
	char cover[1024], out[1024], msg[1024], key[256], def[1100];
	char *argv[10];
	int n = 0, ecc;

	ui_print(stderr, "\n  {b}Embed a message{/}\n\n");
	if (ui_prompt("Cover image (.jpg/.png/.ppm/.pnm)", NULL, cover, sizeof(cover)) ||
	    cover[0] == '\0')
		return;
	if (ui_prompt("Message file to hide", NULL, msg, sizeof(msg)) ||
	    msg[0] == '\0')
		return;
	snprintf(def, sizeof(def), "larp-out%s", file_ext(cover));
	if (ui_prompt("Output image", def, out, sizeof(out)))
		return;
	if (ui_prompt_secret("Passphrase (Enter = public, anyone can read)", key, sizeof(key)))
		return;
	ecc = ui_confirm("Use error-correcting encoding?", 0);

	if (key[0] != '\0')
		lg_setenv("LARPGUESS_KEY", key);

	argv[n++] = (char *)self;
	argv[n++] = "-d";
	argv[n++] = msg;
	if (ecc)
		argv[n++] = "-e";
	argv[n++] = "--";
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
	if (ui_prompt_secret("Passphrase (Enter = none)", key, sizeof(key)))
		return;
	ecc = ui_confirm("Was error-correcting encoding used?", 0);

	if (key[0] != '\0')
		lg_setenv("LARPGUESS_KEY", key);

	argv[n++] = (char *)self;
	argv[n++] = "-r";
	if (ecc)
		argv[n++] = "-e";
	argv[n++] = "--";
	argv[n++] = stego;
	argv[n++] = out;
	argv[n] = NULL;
	launch(self, argv);
}

/* info and clean on one file; both run the normal command */
static void
menu_file_verb(const char *self, const char *verb, int destructive)
{
	char file[1024];
	char *argv[5];

	if (ui_prompt("File", NULL, file, sizeof(file)) || file[0] == '\0')
		return;
	if (destructive && !ui_confirm("Replace it with a cleaned copy? "
	    "This can't be undone", 0))
		return;
	argv[0] = (char *)self;
	argv[1] = (char *)verb;
	argv[2] = "--";
	argv[3] = file;
	argv[4] = NULL;
	launch(self, argv);
}

void
menu_run(const char *self)
{
	char choice[16];

	for (;;) {
		ui_banner(stderr);
		fputs("  ", stderr);
		print_version(stderr);	/* says so when outdated */
		fputs("\n", stderr);
		ui_print(stderr, "  {mag}{b}1{/}  Embed      {dim}hide a message in an image{/}\n");
		ui_print(stderr, "  {mag}{b}2{/}  Extract    {dim}recover a hidden message{/}\n");
		ui_print(stderr, "  {mag}{b}3{/}  Help       {dim}all options and examples{/}\n");
		ui_print(stderr, "  {mag}{b}4{/}  Info       {dim}what a file can hold{/}\n");
		ui_print(stderr, "  {mag}{b}5{/}  Clean      {dim}remove hidden data from a file{/}\n");
		ui_print(stderr, "  {mag}{b}6{/}  Update     {dim}install the newest version{/}\n");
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
		case '4':
			menu_file_verb(self, "info", 0);
			break;
		case '5':
			menu_file_verb(self, "clean", 1);
			break;
		case '6': {
			char *argv[] = { (char *)self, "update", NULL };

			launch(self, argv);
			break;
		}
		case 'q':
		case 'Q':
			return;
		default:
			ui_warn("pick 1 to 6 or q\n");
		}
	}
}

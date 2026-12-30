/*
 * Larpguess - Universal Steganograpy Tool
 *
 * Copyright 1999-2001 Niels Provos <provos@citi.umich.edu>
 * Copyright 2002      Samuele Giovanni Tonon <samu@debian.org>
 * Copyright 2016      Joao Eriberto Mota Filho <eriberto@debian.org>
 * Copyright 2017      Chris Rorvick <chris@rorvick.com>
 * Copyright 2020      Robin Vobruba <hoijui.quaero@gmail.com>
 * Copyright 2021      Daniel T. Borelli <daltomi@disroot.org>
 * Features
 * - preserves frequency count based statistics
 * - multiple data embedding
 * - PRNG driven selection of bits
 * - error correcting encoding
 * - modular architecture for different selection and embedding algorithms
 */

/*
 * Copyright 1999-2001 Niels Provos <provos@citi.umich.edu>
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. All advertising materials mentioning features or use of this software
 *    must display the following acknowledgement:
 *      This product includes software developed by Niels Provos.
 * 4. The name of the author may not be used to endorse or promote products
 *    derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
 * OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
 * NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "app.h"

void
print_version(FILE *f)
{
	const char *latest = newer_version();

	ui_print(f, "{mag}{b}LarpGuess{/} %s", LARP_VERSION);
	if (latest != NULL)
		ui_print(f, " {yel}{b}(outdated: %s available, run: larp "
		    "update){/}", latest);
	ui_print(f, " {dim}- fork of OutGuess 0.4 Universal Stego 1999-2021 "
	    "Niels Provos and others{/}\n");
}

static void
help_opt(FILE *f, const char *flags, const char *desc)
{
	ui_print(f, "  {grn}%-26s{/} %s\n", flags, desc);
}

void
print_help(FILE *f, const char *progname)
{
	const char *prog = lg_basename(progname);

	update_notice(f);
	ui_banner(f);
	print_version(f);
	ui_print(f, "\n{b}{yel}USAGE{/}\n");
	ui_print(f, "  %s {dim}[options]{/} [<input file> [<output file>]]\n", prog);
	ui_print(f, "  %s {b}hide|read|scan{/} {dim}...{/}   (short commands, see below)\n", prog);
	ui_print(f, "  %s {dim}(no arguments in a terminal opens the menu){/}\n", prog);

	ui_print(f, "\n{b}{yel}COMMANDS{/} {dim}(easier aliases, the classic options below still work){/}\n");
	help_opt(f, "hide <msg> <cover> [out]", "same as -d; <msg> is a file, literal text or - (stdin)");
	help_opt(f, "read <image> [out]", "same as -r; prints to the screen without [out]");
	help_opt(f, "info <file>...", "size, capacity and whether hidden data is visible");
	help_opt(f, "clean <file>...", "wipe what LarpGuess hid in covers (see CLEANING)");
	help_opt(f, "fingerprint <key.pub>", "show a public key's fingerprint");
	help_opt(f, "update [--yes]", "install the newest signed release from GitHub");
	help_opt(f, "update --source", "the same, but compile it on this device");
	help_opt(f, "sign <file> <key>", "write <file>.sig with a secret key");
	help_opt(f, "verify <file> [pub]", "check <file>.sig (default: the release key)");
	help_opt(f, "scan <image>...", "look for a hidden message (uses -k key)");
	help_opt(f, "", "also: embed/write, extract/reveal/show, check/detect");
	help_opt(f, "menu | help | version", "same as -M | -h | -V");
	help_opt(f, "h r s m v hp kg st",
	    "short: hide read scan menu version help keygen selftest");
	help_opt(f, "larp", "short name for larpguess (after install)");
	help_opt(f, "--nc --pub --vf ...",
	    "every long option has a short form: docs/DOCUMENTATION.md");

	ui_print(f, "\n{b}{yel}COVERS{/}\n");
	help_opt(f, "jpg png ppm pnm", "hidden in the image data");
	help_opt(f, "txt md", "invisible Unicode characters");
	help_opt(f, "mp3 m4a mp4 m4v mov", "stored in a part players skip");

	ui_print(f, "\n{b}{yel}MODES{/}\n");
	help_opt(f, "-d, --data <file>", "embed <file> into the input image");
	help_opt(f, "-r, --retrieve", "extract a hidden message from the input");
	help_opt(f, "-M, --menu", "interactive menu");

	ui_print(f, "\n{b}{yel}KEYS{/}\n");
	help_opt(f, "-k, --key <key>", "passphrase (or set $LARPGUESS_KEY)");
	help_opt(f, "-K, --key2 <key>", "passphrase for the 2nd dataset");
	help_opt(f, "-D, --data2 <file>", "2nd dataset (plausible deniability)");
	help_opt(f, "--larponly, --lo", "format only LarpGuess reads (OutGuess can't)");

	ui_print(f, "\n{b}{yel}PUBLIC PAYLOADS{/} {dim}(plain text, no passphrase: anyone can read it){/}\n");
	help_opt(f, "--public", "on hide: store the message as readable plain text");
	help_opt(f, "", "(no -k; combine with --sign so readers can check the author)");
	help_opt(f, "", "read without -k: public payloads are found automatically");
	help_opt(f, "-r --public", "read a public payload only (error if there is none)");

	ui_print(f, "\n{b}{yel}SIGNATURES{/} {dim}(built-in Ed25519, hidden together with the message){/}\n");
	help_opt(f, "--signature[=TEXT]", "hide a stamp (default \"larpguess\") next to the message");
	help_opt(f, "--sign <key file>", "sign the hidden message with a secret key");
	help_opt(f, "--verify <pub file>", "on read: require a valid signature by this key");
	help_opt(f, "", "(the key inside an image is never trusted on its own)");
	help_opt(f, "keygen <name>", "make <name>.key (secret) and <name>.pub (public)");
	help_opt(f, "selftest", "run the built-in crypto known-answer tests");

	ui_print(f, "\n{b}{yel}CLEANING AND SAFETY{/}\n");
	help_opt(f, "--clean <file>...", "wipe what LarpGuess hid, replacing each file");
	help_opt(f, "-o <out>", "with one file: write the cleaned copy here instead");
	help_opt(f, "", "images get random low bits; text, audio and video lose the data");
	help_opt(f, "--strong", "with hide: Argon2id + ChaCha20-Poly1305 (needs 0.7.0 to read;");
	help_opt(f, "", "images are read back with --strong or --lo)");
	help_opt(f, "--classic", "with hide and no -k: the old default-key format (OutGuess");
	help_opt(f, "", "compatible). Without it, no passphrase means --public");
	help_opt(f, "--dry-run", "with hide: check the message fits, write nothing");
	help_opt(f, "--wipe", "with hide: read the output back, then overwrite and remove");
	help_opt(f, "", "the cover (needs -k KEY, --public or --lo)");
	help_opt(f, "-  (or -d -)", "read the message from standard input");
	ui_print(f, "\n{b}{yel}TUNING{/}\n");
	help_opt(f, "-e, --ecc / -E, --ecc2", "error correcting encoding (1st / 2nd)");
	help_opt(f, "-s, --start <n>", "iteration start (-S, --start2: 2nd)");
	help_opt(f, "-i, --iterations <n>", "iteration limit (-I, --iterations2)");
	help_opt(f, "-x, --derive <n>", "number of key derivations to try");
	help_opt(f, "-p, --param <param>", "parameter for the destination handler");
	help_opt(f, "-m, --mark", "with hide: brighten changed pixels; -m <image>: show the data (PNG/PPM)");
	help_opt(f, "-t, --stats", "collect statistic information");
	help_opt(f, "-F[+-], --no-foil", "statistical steganalysis foiling (default on)");
#ifdef FOURIER
#ifdef FOURIER
	help_opt(f, "-f, --fourier", "fourier transform modified image");
#endif
#endif /* FOURIER */

	ui_print(f, "\n{b}{yel}GENERAL{/}\n");
	help_opt(f, "--color[=auto|always|never]", "colored output (default auto)");
	help_opt(f, "--no-color", "same as --color=never (also: $NO_COLOR)");
	help_opt(f, "-V, --version", "print version and exit");
	help_opt(f, "-h, --help", "print this help and exit");

	ui_print(f, "\n{b}{yel}EXAMPLES{/}\n");
	ui_print(f, "  {dim}# hide secret.txt in a photo{/}\n");
	ui_print(f, "  %s -k \"my passphrase\" -d secret.txt cover.jpg out.jpg\n", prog);
	ui_print(f, "  {dim}# read it back{/}\n");
	ui_print(f, "  %s -k \"my passphrase\" -r out.jpg secret.out\n", prog);
	ui_print(f, "  {dim}# the same with the short commands{/}\n");
	ui_print(f, "  %s hide -k pass secret.txt cover.jpg out.jpg\n", prog);
	ui_print(f, "  %s hide -k pass \"meet at 9\" cover.jpg out.jpg\n", prog);
	ui_print(f, "  %s read -k pass out.jpg\n", prog);
	ui_print(f, "  %s scan -k pass *.jpg\n", prog);
	ui_print(f, "  {dim}# a signed message anybody can read, and check against alice.pub{/}\n");
	ui_print(f, "  %s --public --sign alice.key -d msg.txt cover.png out.png\n", prog);
	ui_print(f, "  %s --verify alice.pub -r out.png msg.out\n\n", prog);
}

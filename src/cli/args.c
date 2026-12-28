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

/*
 * An unquoted name with spaces arrives as several arguments. Return them
 * joined if that names an existing, supported carrier and the first word
 * alone is not a file; otherwise NULL. Runs of spaces can't be recovered.
 */
char *
join_name(char **argv, int n)
{
	static char buf[4096];
	size_t len = 0;
	FILE *f;
	int i;

	if ((f = fopen(argv[0], "rb")) != NULL) {
		fclose(f);
		return NULL;
	}
	for (i = 0; i < n; i++) {
		int w = snprintf(buf + len, sizeof(buf) - len, "%s%s",
		    i ? " " : "", argv[i]);

		if (w < 0 || (size_t)w >= sizeof(buf) - len)
			return NULL;
		len += w;
	}
	if (!blob_type(buf) && get_handler(buf) == NULL)
		return NULL;
	if ((f = fopen(buf, "rb")) == NULL)
		return NULL;
	fclose(f);
	return buf;
}

/* -p, -s, -i and friends: a typo must not quietly become 0 */
void
need_number(int opt, const char *arg)
{
	if (*arg == '\0' || strspn(arg, "0123456789") != strlen(arg)) {
		ui_err("-%c needs a number, not '%s'\n", opt, arg);
		exit(1);
	}
}

/* Say so when a flag can't do anything in this command, instead of dropping
 * it silently. seen[] is indexed by option character or code. */
void
warn_ignored(const char *seen, int reading, int second, int blob, int jpeg)
{
	static const struct {
		int opt;
		const char *name;
	} hide_only[] = {
		{ 'd', "-d" }, { 'D', "-D" }, { 'S', "-S" }, { 'I', "-I" },
		{ 'x', "-x" }, { 'p', "-p" }, { 'F', "-F" }, { 's', "-s" },
		{ 'i', "-i" }, { 'm', "-m" }, { OPT_SIGN, "--sign" },
		{ OPT_SIGNATURE, "--signature" }, { OPT_CLASSIC, "--classic" }
	}, second_only[] = {
		{ 'E', "-E" }, { 'S', "-S" }, { 'I', "-I" }, { 'x', "-x" }
	}, pixels_only[] = {
		{ 'p', "-p" }, { 'F', "-F" }, { 's', "-s" }, { 'i', "-i" },
		{ 't', "-t" }
	};
	size_t i;

	if (reading) {
		for (i = 0; i < sizeof(hide_only) / sizeof(hide_only[0]); i++)
			if (seen[hide_only[i].opt])
				ui_warn("%s is ignored when reading\n",
				    hide_only[i].name);
		return;
	}
	if (seen[OPT_VERIFY])
		ui_warn("--verify is ignored when hiding: it checks a signature "
		    "while reading\n");
	if (!second)
		for (i = 0; i < sizeof(second_only) / sizeof(second_only[0]); i++)
			if (seen[second_only[i].opt])
				ui_warn("%s is ignored without -D (a second "
				    "message)\n", second_only[i].name);
	if (blob) {
		for (i = 0; i < sizeof(pixels_only) / sizeof(pixels_only[0]); i++)
			if (seen[pixels_only[i].opt])
				ui_warn("%s only affects images; ignored here\n",
				    pixels_only[i].name);
	} else if (seen['p'] && !jpeg)
		ui_warn("-p sets JPEG quality; it does nothing for this format\n");
}

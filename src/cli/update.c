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

/* 1 when dotted version a is older than b */
static int
version_older(const char *a, const char *b)
{
	while (*a != '\0' || *b != '\0') {
		char *ea, *eb;
		unsigned long x = strtoul(a, &ea, 10), y = strtoul(b, &eb, 10);

		if (x != y)
			return x < y;
		a = *ea == '.' ? ea + 1 : ea;
		b = *eb == '.' ? eb + 1 : eb;
	}
	return 0;
}

#define VERSION_URL \
    "https://raw.githubusercontent.com/nivalox/larpguess/refs/heads/master/version.txt"

/* Help only: ask the project's version.txt whether there is a newer release.
 * Uses curl for at most 2 seconds and says nothing if anything goes wrong.
 * LARPGUESS_NO_UPDATE_CHECK=1 turns it off. */
void
update_notice(FILE *f)
{
	const char *off = getenv("LARPGUESS_NO_UPDATE_CHECK");
	char path[512], latest[32];
	char *args[] = { "curl", "-fsSL", "--max-time", "2", "--max-filesize",
	    "64", "-o", path, VERSION_URL, NULL };
	size_t n = 0;
	FILE *in;

	if ((off != NULL && *off != '\0') ||
	    lg_make_temp(path, sizeof(path), "larpguess-ver") != 0)
		return;
	if (lg_spawn_wait("curl", args) == 0 && (in = fopen(path, "rb")) != NULL) {
		n = fread(latest, 1, sizeof(latest) - 1, in);
		fclose(in);
	}
	remove(path);
	while (n > 0 && strchr(" \t\r\n", latest[n - 1]) != NULL)
		n--;
	latest[n] = '\0';
	/* it comes from the network: digits and dots only */
	if (n == 0 || latest[0] < '0' || latest[0] > '9' ||
	    strspn(latest, "0123456789.") != n)
		return;
	if (version_older(VERSION, latest))
		ui_print(f, "{yel}{b}[!] Your LarpGuess (%s) is outdated: %s is "
		    "available.{/}\n\n", VERSION, latest);
}

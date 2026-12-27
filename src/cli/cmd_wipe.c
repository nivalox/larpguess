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

/* Overwrite a file with random bytes, then remove it. */
static void
wipe_file(const char *path)
{
	FILE *f = fopen(path, "r+b");
	long size = 0;
	unsigned char buf[4096];
	int ok = f != NULL;

	if (ok) {
		if (fseek(f, 0, SEEK_END) != 0 || (size = ftell(f)) < 0 ||
		    fseek(f, 0, SEEK_SET) != 0)
			ok = 0;
	}
	while (ok && size > 0) {
		size_t k = size < (long)sizeof(buf) ? (size_t)size : sizeof(buf);

		if (lg_random(buf, k) != 0 || fwrite(buf, 1, k, f) != k)
			ok = 0;
		size -= (long)k;
	}
	if (ok && sync_file(f) != 0)
		ok = 0;
	if (f != NULL && fclose(f) != 0)
		ok = 0;
	if (!ok) {
		ui_err("can't overwrite '%s': the cover may be partly overwritten; "
		    "the hidden copy is intact\n", path);
		exit(1);
	}
	if (remove(path) != 0) {
		ui_err("can't remove '%s': %s (its contents are already overwritten)\n",
		    path, strerror(errno));
		exit(1);
	}
	ui_print(stderr, "{grn}wiped:{/} %s overwritten and removed\n", path);
}

/* --wipe: read the new output back with the same key and check it is the
 * message. Only then is the cover overwritten and removed. A failed check
 * keeps the cover and exits with an error. */
void
wipe_cover(const char *exe, const char *msgpath, const char *cover,
    const char *out, const char *key, int dopublic, int dolarp)
{
	char scratch[512];
	char *child[8];
	int n = 0, rc;

	if (lg_make_temp(scratch, sizeof(scratch), "larpguess-verify") != 0) {
		ui_err("can't create a temporary file: %s\n", strerror(errno));
		exit(1);
	}
	child[n++] = (char *)exe;
	child[n++] = "-r";
	if (dopublic)
		child[n++] = "--public";
	if (dolarp)
		child[n++] = "--larponly";
	child[n++] = "--";		/* a file name may start with '-' */
	child[n++] = (char *)out;
	child[n++] = scratch;
	child[n] = NULL;
	{
		FILE *f = fopen(out, "r+b");

		/* the only other copy must be on disk before the cover goes */
		if (f == NULL || sync_file(f) != 0 || fclose(f) != 0) {
			ui_err("--wipe: can't flush %s to disk, so %s was kept\n",
			    out, cover);
			exit(1);
		}
	}
	ui_print(stderr, "{cyn}Verifying:{/} reading %s back\n", out);
	if (!dopublic)
		lg_setenv("LARPGUESS_KEY", key);	/* the key the message was hidden with */
	rc = lg_spawn_wait(exe, child);
	if (rc != 0 || !files_equal(msgpath, scratch)) {
		remove(scratch);
		ui_err("--wipe: %s did not read back as the message, so %s was kept\n",
		    out, cover);
		exit(1);
	}
	remove(scratch);
	wipe_file(cover);
}

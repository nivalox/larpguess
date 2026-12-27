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

/* everything that can be checked about a --clean before anything is written */
void
clean_check(char *in, char *out)
{
	struct stat st;
	int type;

	plain_file("--clean", in, &st);
	type = blob_type(in);
	if (type == BLOB_NONE && get_handler(in) == NULL)
		unsupported_format(in);
	if (out == NULL) {
		if (st.st_nlink > 1) {
			ui_err("--clean refused: '%s' has other hard links, which would "
			    "keep the data (use -o to write a cleaned copy)\n", in);
			exit(1);
		}
		return;
	}
	if (blob_type(out) != type ||
	    (type == BLOB_NONE && get_handler(out) != get_handler(in))) {
		ui_err("--clean: -o '%s' must have the same format as '%s'\n", out, in);
		exit(1);
	}
	if (is_symlink(out) || stat(out, &st) == 0)
		plain_file("--clean", out, &st);
}

/* --clean: remove what LarpGuess hid in a cover, on purpose. Image carriers
 * get every bit replaced with random bits. Text, MP3 and MP4 lose the
 * structure they carry. The new file is built next to the target and moved
 * over it only when it is complete and on disk. */
void
clean_run(char *in, char *out, char *quality)
{
	static char jpeg_default[] = "95";	/* keep more of the picture */
	const char *target = out != NULL ? out : in;
	int type = blob_type(in), tries = 0;
	size_t len = strlen(target) + 32, n = 0, removed = 0;
	u_char *res = NULL;
	handler *h = NULL;
	image *img = NULL;
	bitmap bm;
	struct stat st;
	char *tmp;
	FILE *f;

	if (type != BLOB_NONE) {
		u_char *file;
		int flen;
		const char *err = NULL;

		mmap_file(in, &file, &flen);
		res = blob_clean(type, file, (size_t)flen, &n, &removed, &err);
		munmap_file(file, flen);
		if (res == NULL) {
			ui_err("%s: %s\n", in, err);
			exit(1);
		}
		if (removed == 0 && out == NULL) {
			ui_print(stderr, "{grn}clean:{/} %s had nothing to remove; "
			    "left untouched\n", in);
			free(res);
			return;
		}
	} else {
		h = get_handler(in);
		f = fopen(in, "rb");
		if (f == NULL) {
			ui_err("Can't open input file '%s': %s\n", in, strerror(errno));
			exit(1);
		}
		img = h->read(f);
		fclose(f);
		h->init(h == &jpg_handler ?
		    (quality != NULL ? quality : jpeg_default) : quality);
		h->get_bitmap(&bm, img, 0);
		if (bm.bytes <= 0 || lg_random(bm.bitmap, bm.bytes) != 0) {
			ui_err("can't get random bytes for --clean\n");
			exit(1);
		}
		h->put_bitmap(img, &bm, 0);
	}

	/* keep the permissions of the file being replaced (or of the source) */
	if (stat(target, &st) != 0 && stat(in, &st) != 0) {
		ui_err("can't open '%s': %s\n", in, strerror(errno));
		exit(1);
	}
	tmp = checkedmalloc(len);
	do {
		unsigned char r[4];

		if (lg_random(r, sizeof(r)) != 0 || ++tries > 8) {
			ui_err("can't create a temporary file next to '%s': %s\n",
			    target, strerror(errno));
			exit(1);
		}
		snprintf(tmp, len, "%s.%02x%02x%02x%02x.lgclean", target,
		    r[0], r[1], r[2], r[3]);
	} while ((f = lg_create_private(tmp)) == NULL);
	cleanup_path = tmp;		/* removed again if we fail */

	if (type != BLOB_NONE) {
		if (fwrite(res, 1, n, f) != n) {
			ui_err("can't write '%s': %s\n", tmp, strerror(errno));
			exit(1);
		}
		free(res);
	} else
		h->write(f, img);
	if (ferror(f) || sync_file(f) != 0 || fclose(f) != 0) {
		ui_err("error while writing '%s': %s\n", tmp, strerror(errno));
		exit(1);
	}
#ifndef _WIN32
	if (chmod(tmp, st.st_mode & 07777) != 0)
		ui_warn("could not keep the permissions of '%s'\n", target);
#endif
	cleanup_path = NULL;
	commit_file(tmp, target);
	free(tmp);
	if (type == BLOB_TXT)
		ui_print(stderr, "{grn}cleaned:{/} %s, removed %lu invisible "
		    "characters\n", target, (unsigned long)removed);
	else if (type != BLOB_NONE)
		ui_print(stderr, "{grn}cleaned:{/} %s, %s\n", target,
		    removed == 0 ? "no LarpGuess data found, copied unchanged" :
		    type == BLOB_MP3 ? "removed the hidden APE item" :
		    "removed the free box at the end");
	else
		ui_print(stderr, "{grn}cleaned:{/} %s, %d carrier bits randomized "
		    "(picture re-saved; camera metadata is not kept)\n", target,
		    bm.bits);
}

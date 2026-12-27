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

/* hide into / read from a text, audio or video file */
void
blob_run(int type, char **argv, int argc, const char *datafile,
    const char *key, const char *verify_path, int dopublic, int sealed_only,
    int dryrun)
{
	u_char *file, *out;
	const char *err = NULL;
	size_t n;
	int flen, mlen, public_ok = 0;
	FILE *f = stdout;

	mmap_file(argv[0], &file, &flen);
	/* status goes to stderr: stdout may carry the file or message */
	ui_print(stderr, "{cyn}Reading:{/} %s (%s cover, %d bytes)\n", argv[0],
	    type == BLOB_TXT ? "text" : type == BLOB_MP4 ? "MP4" : "MP3", flen);
	if (datafile != NULL) {
		u_char *msg;

		mmap_file((char *)datafile, &msg, &mlen);
		if (mlen <= 0 || mlen > LGS_MAXTOTAL) {
			ui_err("the message is empty or larger than 65535 bytes\n");
			exit(1);
		}
		out = blob_hide(type, file, (size_t)flen, msg, (size_t)mlen, &n,
		    &err);
		if (out != NULL)
			ui_print(stderr, "{cyn}Embedded:{/} %d byte payload, "
			    "output %lu bytes (%+ld)\n", mlen, (unsigned long)n,
			    (long)n - (long)flen);
		munmap_file(msg, mlen);
	} else
		out = blob_find(type, file, (size_t)flen, &n, &err);
	munmap_file(file, flen);	/* before writing: may be the same file */
	if (out == NULL) {
		ui_err("%s: %s\n", argv[0], err);
		exit(1);
	}

	if (dryrun) {
		free(out);
		ui_print(stderr, "{grn}dry run:{/} the message fits; nothing was "
		    "written\n");
		return;
	}

	if (datafile == NULL) {
		const unsigned char *inner;
		size_t ilen;
		int rc = lgs_pub_unwrap(out, n, &inner, &ilen);

		if (rc == LGP_DAMAGED) {
			ui_err("damaged public payload\n");
			exit(1);
		}
		if (rc == LGP_OK && sealed_only) {
			ui_err("%s holds a public payload, "
			    "not one sealed with your passphrase; use --public "
			    "to read it\n", argv[0]);
			exit(1);
		}
		if (rc == LGP_OK) {
			public_ok = 1;
			memmove(out, inner, ilen);
			n = ilen;
		} else {
			lgo_keys k;
			size_t m;

			lgo_derive(key, &k);
			if (dopublic || lgo_open(&k, out, n, &m) != 0) {
				ui_err("can't open the payload (wrong passphrase "
				    "or altered file)\n");
				exit(1);
			}
			n = m;
			lgo_wipe(&k);
		}
		mlen = (int)n;
		check_trailer(out, &mlen, verify_path, public_ok);
		n = (size_t)mlen;
	}

	if (datafile == NULL)
		ui_print(stderr, "{cyn}Message:{/} %lu bytes\n",
		    (unsigned long)n);
	if (argc == 2) {
		ui_print(stderr, "{cyn}Writing:{/} %s\n", argv[1]);
		f = open_output(argv[1]);
	} else if (!lg_isatty(STDOUT_FILENO))
		lg_set_binary(stdout);
	fwrite(out, 1, n, f);
	finish_output(f);
	free(out);
	cleanup_path = NULL;
}

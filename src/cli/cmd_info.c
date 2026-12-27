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

/* info <file>: what kind of cover it is, how much it can carry, and whether
 * LarpGuess data can be seen without a key (only text, MP3 and MP4 can). */
void
info_run(char *path, char *quality)
{
	int type = blob_type(path);

	if (type != BLOB_NONE) {
		u_char *file, *found;
		int flen;
		size_t plen = 0;
		const char *err = NULL;
		const char *kind = type == BLOB_TXT ? "text" :
		    type == BLOB_MP3 ? "MP3" : "MP4 family";

		mmap_file(path, &file, &flen);
		ui_print(stdout, "{b}cover{/}     %s\n", path);
		ui_print(stdout, "{b}format{/}    %s, %d bytes\n", kind, flen);
		found = blob_find(type, file, (size_t)flen, &plen, &err);
		if (found != NULL) {
			ui_print(stdout, "{b}hidden{/}    {yel}%lu bytes{/} in the place LarpGuess uses "
			    "{dim}(encrypted or public){/}\n", (unsigned long)plen);
			free(found);
		} else
			ui_print(stdout, "{b}hidden{/}    none found\n");
		munmap_file(file, flen);
		ui_print(stdout, "{b}capacity{/}  up to 65535 bytes per message\n");
		return;
	}
	{
		handler *h = get_handler(path);
		FILE *fin;
		image *img;
		bitmap bm;

		if (h == NULL)
			unsupported_format(path);
		fin = fopen(path, "rb");
		if (fin == NULL) {
			ui_err("Can't open input file '%s': %s\n", path, strerror(errno));
			exit(1);
		}
		img = h->read(fin);
		fclose(fin);
		if (quality != NULL)
			h->init(quality);
		h->get_bitmap(&bm, img, 0);
		ui_print(stdout, "{b}cover{/}     %s\n", path);
		ui_print(stdout, "{b}format{/}    %s, %d x %d, %d channel%s\n",
		    handler_name(h), img->x, img->y, img->depth,
		    img->depth == 1 ? "" : "s");
		ui_print(stdout, "{b}capacity{/}  %d carrier bits, at most about %d bytes "
		    "(less with signatures, --lo or -e)\n", bm.bits, bm.bits / 16);
		ui_print(stdout, "{b}hidden{/}    not visible without the key "
		    "{dim}(try: larp scan FILE -k KEY){/}\n");
	}
}

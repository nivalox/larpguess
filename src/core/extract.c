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

/* -m on a lone image: record every bit the reader visits */
int steg_trace;

u_int32_t
steg_retrbyte(bitmap *bitmap, int bits, iterator *iter)
{
	u_int32_t i = ITERATOR_CURRENT(iter);
	int where;
	u_int32_t tmp = 0;

	for (where = 0; where < bits; where++) {
		tmp |= (TEST_BIT(bitmap->bitmap, i) ? 1 : 0) << where;
		if (steg_trace)
			WRITE_BIT(bitmap->locked, i, 1);

		i = iterator_next(iter, bitmap);
	}

	return tmp;
}

/*
 * Bounds-checked steg_retrbyte(). The walk can leave the bitmap when the
 * parameters are wrong (bad passphrase, an image without a message) or when
 * an older build embedded a truncated message. Bits outside read as zero.
 * Returns 0, or -1 if any bit was outside.
 */
static int
checked_retrbyte(bitmap *bitmap, iterator *iter, u_int32_t *out)
{
	u_int32_t tmp = 0;
	int where, rc = 0, i = ITERATOR_CURRENT(iter);

	for (where = 0; where < 8; where++) {
		if (steg_trace && i >= 0 && (size_t)i < bitmap->bits)
			WRITE_BIT(bitmap->locked, i, 1);
		if (i < 0 || i >= bitmap->bits) {
			rc = -1;
			break;	/* stop advancing: off must not overflow */
		}
		tmp |= (TEST_BIT(bitmap->bitmap, i) ? 1 : 0) << where;
		i = iterator_next(iter, bitmap);
	}
	*out = tmp;
	return rc;
}

u_char *
steg_retrieve(int *len, bitmap *bitmap, iterator *iter, struct arc4_stream *as,
	      int flags)
{
	u_int32_t n;
	int i;
	u_int32_t origlen;
	u_int16_t seed;
	int datalen;
	u_char *buf;
	u_int8_t *tmpbuf;
	int outside;

	datalen = 4;
	encode_data(NULL, &datalen, NULL, flags);
	tmpbuf = checkedmalloc(datalen);

	for (i = 0; i < datalen; i++) {
		u_int32_t b;

		if (checked_retrbyte(bitmap, iter, &b) != 0) {
			if (flags & STEG_PROBE) {
				free(tmpbuf);
				return NULL;
			}
			fprintf(stderr, "Steg retrieve: the image is too small "
			    "to hold a message\n");
			exit(1);
		}
		tmpbuf[i] = b;
	}

	buf = decode_data (tmpbuf, &datalen, as, flags);

	if (datalen != 4) {
		if (flags & STEG_PROBE) {
			free(tmpbuf);
			free(buf);
			return NULL;
		}
		fprintf (stderr, "Steg retrieve: wrong data len: %d\n",
			 datalen);
		exit (1);
	}

	free (tmpbuf);

	seed = buf[0] | (buf[1] << 8);
	origlen = datalen = buf[2] | (buf[3] << 8);

	free (buf);

	if (!(flags & STEG_PROBE))
		fprintf(stderr, "Steg retrieve: seed: %d, len: %d\n", seed, datalen);

	if (datalen > bitmap->bytes) {
		if (flags & STEG_PROBE)
			return NULL;
		ui_err("no message found: nothing is hidden here, the "
		    "passphrase is wrong, the image was altered, or it was "
		    "hidden with -e (length %d > %d)\n", datalen, bitmap->bytes);
		exit(1);
	}

	/* A payload that steg_embed() accepted fills at most half of the
	 * bitmap, and a public frame is never shorter than its overhead. */
	if ((flags & STEG_PROBE) && (datalen < LGS_PUB_OVERHEAD ||
	    bitmap->bits / (datalen * 8) < 2))
		return NULL;

	buf = checkedmalloc(datalen);

	iterator_seed(iter, bitmap, seed);

	n = 0;
	outside = 0;
	while (datalen > 0) {
		u_int32_t b;

		iterator_adapt(iter, bitmap, datalen);
		if (checked_retrbyte(bitmap, iter, &b) != 0) {
			if (flags & STEG_PROBE) {
				free(buf);
				return NULL;
			}
			outside++;
		}
		buf[n++] = b;
		datalen --;
	}
	if (outside)
		fprintf(stderr, "warning: %d byte(s) lie outside the image; the "
		    "output is incomplete or garbage (wrong passphrase, or hidden "
		    "by an older version that could truncate)\n", outside);

	*len = origlen;
	return buf;
}

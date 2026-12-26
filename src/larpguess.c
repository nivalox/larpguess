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

#include <sys/types.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <io.h>		/* _commit */
#endif
#include <sys/stat.h>
#include "config.h"

#ifdef HAVE_MMAP
#include <sys/mman.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <fcntl.h>
#include <math.h>
#include <string.h>
#include <errno.h>

#include "compat.h"
#ifdef LARP_NEED_GETOPT
#include <sys/stat.h>
#include "getopt_compat.h"	/* after the system headers: renames optarg etc. */
#else
#include <getopt.h>
#endif

#include "arc.h"
#include "larpguess.h"
#include "golay.h"
#include "pnm.h"
#include "jpg.h"
#include "png.h"
#include "iterator.h"
#include "ui.h"
#include "sig.h"
#include "larp.h"
#include "strong.h"
#include "blob.h"

#if defined(_WIN32) && defined(__MINGW32__)
/* cmd.exe and PowerShell do not expand *.jpg: let the C runtime do it */
int _dowildcard = -1;
#endif

#ifndef MAP_FAILED
/* Some Linux systems are missing this */
#define MAP_FAILED	(void *)-1
#endif /* MAP_FAILED */

static int steg_err_buf[CODEBITS];
static int steg_err_cnt;
static int steg_errors;
static int steg_encoded;

static int steg_offset[MAX_SEEK];
int steg_foil;
int steg_foilfail;

static int steg_count;
static int steg_mis;
static int steg_mod;
static int steg_data;

/* Exported variables */

int steg_stat;

/* format handlers */

handler *handlers[] = {
	&pnm_handler,
	&jpg_handler,
	&png_handler
};

/* Last resort when the extension is missing or unknown (.jpe, .jfif, no
 * extension, ...): look at the first bytes of an existing file. */
static handler *
sniff_handler(const char *path)
{
	unsigned char m[8];
	size_t n;
	FILE *f = fopen(path, "rb");

	if (f == NULL)
		return NULL;
	n = fread(m, 1, sizeof(m), f);
	fclose(f);
	if (n >= 3 && m[0] == 0xFF && m[1] == 0xD8 && m[2] == 0xFF)
		return &jpg_handler;
	if (n == 8 && memcmp(m, PNG_SIGNATURE, 8) == 0)
		return &png_handler;
	if (n >= 2 && m[0] == 'P' && m[1] >= '4' && m[1] <= '6')
		return &pnm_handler;
	return NULL;
}

handler *
get_handler(char *path)
{
	int i;
	char *name;

	if ((name = strrchr(path, '.')) != NULL) {
		name++;
		for (i = sizeof(handlers)/sizeof(handler *) - 1; i >= 0; i--) {
			if (!strcasecmp(name, handlers[i]->extension))
				return handlers[i];
			else if (handlers[i]->extension_alternative)
				if (!strcasecmp(name, handlers[i]->extension_alternative))
					return handlers[i];
		}
	}

	return sniff_handler(path);
}

void *
checkedmalloc(size_t n)
{
	void *p;

	if (!(p = malloc(n ? n : 1))) {
		fprintf(stderr, "checkedmalloc: not enough memory\n");
		exit(1);
	}

	return p;
}

/*
 * The error correction might allow us to introduce extra errors to
 * avoid modifying data.  Choose to leave bits with high detectability
 * untouched.
 */

void
steg_adjust_errors(bitmap *bitmap, int flags)
{
	int i, j, n, many, flag;
	int priority[ERRORBITS], detect[ERRORBITS];

	many = ERRORBITS - steg_errors;
	for (j = 0; j < many && j < steg_err_cnt; j++) {
		priority[j] = steg_err_buf[j];
		detect[j] = bitmap->detect[priority[j]];
	}

	/* Very simple sort */
	do {
		for (flag = 0, i = 0; i < j - 1; i++)
			if (detect[i] < detect[i + 1]) {
				SWAP(detect[i], detect[i+1]);
				SWAP(priority[i], priority[i+1]);
				flag = 1;
			}
	} while (flag);

	for (i = j; i < steg_err_cnt; i++) {
		for (n = 0; n < j; n++)
			if (detect[n] < bitmap->detect[steg_err_buf[i]])
				break;
		if (n < j - 1) {
			/* shift n..j-2 up by one; moving j - n entries wrote
			 * one element past the end when the arrays were full */
			memmove(detect + n + 1, detect + n,
				(j - n - 1) * sizeof(int));
			memmove(priority + n + 1, priority + n,
				(j - n - 1) * sizeof(int));
		}
		if (n < j) {
			priority[n] = steg_err_buf[i];
			detect[n] = bitmap->detect[steg_err_buf[i]];
		}
	}

	for (i = 0; i < j; i++) {
		if (flags & STEG_EMBED) {
			WRITE_BIT(bitmap->locked, i, 0);
			if (TEST_BIT(bitmap->bitmap, priority[i]))
				WRITE_BIT(bitmap->bitmap, i, 0);
			else
				WRITE_BIT(bitmap->bitmap, i, 1);
		}
		steg_mis--;
		steg_mod -= detect[i];
	}
}

int
steg_embedchunk(bitmap *bitmap, iterator *iter,
		u_int32_t data, int bits, int embed)
{
	int i = ITERATOR_CURRENT(iter);
	u_int8_t bit;
	u_int32_t val;
	u_char *pbits, *plocked;
	int nbits;

	pbits = bitmap->bitmap;
	plocked = bitmap->locked;
	nbits = bitmap->bits;

	while (i < nbits && bits) {
		if ((embed & STEG_ERROR) && !steg_encoded) {
			if (steg_err_cnt > 0)
				steg_adjust_errors(bitmap, embed);
			steg_encoded = CODEBITS;
			steg_errors = 0;
			steg_err_cnt = 0;
			memset(steg_err_buf, 0, sizeof(steg_err_buf));
		}
		steg_encoded--;

		bit = TEST_BIT(pbits, i) ? 1 : 0;
		val = bit ^ (data & 1);
		steg_count++;
		if (val == 1) {
			steg_mod += bitmap->detect[i];
			steg_mis++;
		}

		/* Check if we are allowed to change a bit here */
		if ((val == 1) && TEST_BIT(plocked, i)) {
			if (!(embed & STEG_ERROR) || (++steg_errors > 3))
				return 0;
			val = 2;
		}

		/* Store the bits we changed in error encoding mode */
		if ((embed & STEG_ERROR) && val == 1)
			steg_err_buf[steg_err_cnt++] = i;

		if (val != 2 && (embed & STEG_EMBED)) {
			WRITE_BIT(plocked, i, 1);
      			WRITE_BIT(pbits, i, data & 1);
		}

		data >>= 1;
		bits--;

		i = iterator_next(iter, bitmap);
	}

	/* ran off the end of the image with bits still to place */
	return bits == 0;
}

stegres
steg_embed(bitmap *bitmap, iterator *iter, struct arc4_stream *as,
	   u_char *data, u_int datalen, u_int16_t seed, int embed)
{
	int i, len;
	u_char tmpbuf[4], *encbuf;
	stegres result;

	steg_count = steg_mis = steg_mod = 0;

	memset(&result, 0, sizeof(result));

	if (datalen == 0 || datalen > 0xffff) {
		/* the hidden length field is 16 bit */
		fprintf(stderr, "steg_embed: %s\n", datalen == 0 ?
		    "the message is empty" :
		    "the message is larger than 65535 bytes");
		exit(1);
	}

	if (bitmap->bits / (datalen * 8) < 2) {
		fprintf(stderr, "steg_embed: not enough bits in bitmap "
			"for embedding: %d > %d/2\n",
			datalen * 8, bitmap->bits);
		exit (1);
	}

	if (embed & STEG_EMBED)
		fprintf(stderr, "Embedding data: %d in %d\n",
			datalen * 8, bitmap->bits);

	/* Clear error counter */
	steg_encoded = 0;
	steg_err_cnt = 0;

	/* Encode the seed and datalen */
	tmpbuf[0] = seed & 0xff;
	tmpbuf[1] = seed >> 8;
	tmpbuf[2] = datalen & 0xff;
	tmpbuf[3] = datalen >> 8;

	/* Encode the admin data XXX maybe derive another stream */
	len = 4;
	encbuf = encode_data (tmpbuf, &len, as, embed);

	for (i = 0; i < len; i++)
		if (!steg_embedchunk(bitmap, iter, encbuf[i], 8, embed)) {
			free (encbuf);

			/* If we use error correction or a bit in the seed
			 * was locked, we can go on, otherwise we have to fail.
			 */
			if ((embed & STEG_ERROR) ||
			    steg_count < 16 /* XXX */)
				result.error = STEG_ERR_HEADER;
			else
				result.error = STEG_ERR_PERM;
			return result;
		}
	free (encbuf);

	/* Clear error counter again, a new ECC block starts */
	steg_encoded = 0;

	iterator_seed(iter, bitmap, seed);

	while (ITERATOR_CURRENT(iter) < bitmap->bits && datalen > 0) {
		iterator_adapt(iter, bitmap, datalen);

		u_int32_t tmp = *data++;
		datalen--;

		if (!steg_embedchunk(bitmap, iter, tmp, 8, embed)) {
			result.error = STEG_ERR_BODY;
			return result;
		}
	}

	/* The loop also ends when the walk leaves the image: the rest of the
	 * message would be lost, so this seed does not work. */
	if (datalen > 0) {
		result.error = STEG_ERR_BODY;
		return result;
	}

	/* Final error adjustion after end */
	if ((embed & STEG_ERROR) && steg_err_cnt > 0)
	  steg_adjust_errors(bitmap, embed);

	if (embed & STEG_EMBED) {
		fprintf(stderr, "Bits embedded: %d, "
			"changed: %d(%2.1f%%)[%2.1f%%], "
			"bias: %d, tot: %d, skip: %d\n",
			steg_count, steg_mis,
			(float) 100 * steg_mis/steg_count,
			(float) 100 * steg_mis/steg_data, /* normalized */
			steg_mod,
			ITERATOR_CURRENT(iter),
			ITERATOR_CURRENT(iter) - steg_count);
	}

	result.changed = steg_mis;
	result.bias = steg_mod;

	return result;
}

u_int32_t
steg_retrbyte(bitmap *bitmap, int bits, iterator *iter)
{
	u_int32_t i = ITERATOR_CURRENT(iter);
	int where;
	u_int32_t tmp = 0;

	for (where = 0; where < bits; where++) {
		tmp |= (TEST_BIT(bitmap->bitmap, i) ? 1 : 0) << where;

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
		fprintf(stderr, "Extracted datalen is too long: %d > %d\n",
			datalen, bitmap->bytes);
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

int
steg_find(bitmap *bitmap, iterator *iter, struct arc4_stream *as,
	  int siter, int siterstart,
	  u_char *data, int datalen, int flags)
{
	int half;
	int j, i, size = 0;
	struct arc4_stream tas;
	iterator titer;
	u_int16_t *chstats = NULL;
	stegres result;

	half = datalen * 8 / 2;

	if (!siter && !siterstart)
		siter = DEFAULT_ITER;

	if (siter && siterstart < siter) {
		if (steg_stat) {
			/* Collect stats about changed bit */
			size = siter - siterstart;
			chstats = checkedmalloc(size * sizeof(u_int16_t));
			memset(chstats, 0, size * sizeof(u_int16_t));
		}

		fprintf(stderr, "Finding best embedding...\n");
		int changed = -1, chmin = -1, chmax = -1; j = -STEG_ERR_HEADER;

		for (i = siterstart; i < siter; i++) {
			titer = *iter;
			tas = *as;
			result = steg_embed(bitmap, &titer, &tas,
					 data, datalen, i, flags);
			/* Seed does not effect any more */
			if (result.error == STEG_ERR_PERM)
				return -result.error;
			else if (result.error)
				continue;

			/*
			 * Only count bias, if we do not modifiy many
			 * extra bits for statistical foiling.
			 */
			int tch = result.changed + result.bias;

			if (steg_stat)
				chstats[i - siterstart] = result.changed;

			if (chmax == -1 || result.changed > chmax)
				chmax = result.changed;
			if (chmin == -1 || result.changed < chmin)
				chmin = result.changed;

			if (changed == -1 || tch < changed) {
				changed = tch;
				j = i;
				fprintf(stderr, "%5d: %5d(%3.1f%%)[%3.1f%%], bias %5d(%1.2f), saved: % 5d, total: %5.2f%%\n",
					j, result.changed,
					(float) 100 * steg_mis / steg_count,
					(float) 100 * steg_mis / steg_data,
					result.bias,
					(float)result.bias / steg_mis,
					(half - result.changed) / 8,
					(float) 100 * steg_mis / bitmap->bits);
			}
		}

		if (steg_stat && (chmax - chmin > 1)) {
			double mean = 0, dev, sq;
			int cnt = 0, count = chmax - chmin + 1;
			u_int16_t *chtab;
			int chtabcnt = 0;

			chtab = checkedmalloc(count * sizeof(u_int16_t));
			memset(chtab, 0, count * sizeof(u_int16_t));

			for (i = 0; i < size; i++)
				if (chstats[i] > 0) {
					mean += chstats[i];
					cnt++;
					chtab[chstats[i] - chmin]++;
					chtabcnt++;
				}

			mean = mean / cnt;
			dev = 0;
			for (i = 0; i < size; i++)
				if (chstats[i] > 0) {
					sq = chstats[i] - mean;
					dev += sq * sq;
				}

			fprintf(stderr, "Changed bits. Min: %d, Mean: %f, +- %f, Max: %d\n",
				chmin,
				mean, sqrt(dev / (cnt - 1)),
				chmax);

			if (steg_stat > 1)
				for (i = 0; i < count; i++) {
					if (!chtab[i])
						continue;
					fprintf(stderr, "%d: %.9f\n",
						chmin + i,
						(double)chtab[i]/chtabcnt);
				}

			free (chtab);
			free (chstats);
		}

		fprintf(stderr, "%d, %d: ", j, changed);
	} else
		j = siterstart;

	return j;
}

/* graphic file handling routines */

u_char *
encode_data(u_char *data, int *len, struct arc4_stream *as, int flags)
{
	int j, datalen = *len;
	u_char *encdata;

	if (flags & STEG_ERROR) {
		int eclen, i = 0, length = 0;
		u_int32_t tmp;
		u_int64_t code = 0;
		u_char edata[3];

		datalen = datalen + (3 - (datalen % 3));
		eclen = (datalen * 8 / DATABITS * CODEBITS + 7)/ 8;

		if (data == NULL) {
			*len = eclen;
			return NULL;
		}

		encdata = checkedmalloc(3 * eclen * sizeof(u_char));
		while (datalen > 0) {
			if (datalen > 3)
				memcpy(edata, data, 3);
			else {
				int adj = *len % 3;
				memcpy (edata, data, adj);

				/* Self describing padding */
				for (j = 2; j >= adj; j--)
					edata[j] = j - adj;
			}
			tmp = edata[0];
			tmp |= edata[1] << 8;
			tmp |= edata[2] << 16;

			data += 3;
			datalen -= 3;

			for (j = 0; j < 2; j++) {
				code |= ENCODE(tmp & DATAMASK) << length;
				length += CODEBITS;
				while (length >= 8) {
					encdata[i++] = code & 0xff;
					code >>= 8;
					length -= 8;
				}
				tmp >>= DATABITS;
			}
		}

		/* Encode the rest */
		if (length > 0)
			encdata[i++] = code & 0xff;

		datalen = eclen;
		data = encdata;
	} else {
		if (data == NULL) {
			*len = datalen;
			return NULL;
		}
		encdata = checkedmalloc(datalen * sizeof(u_char));
	}

	if (datalen > 0 && (data == NULL || as == NULL)) {
		/*
		 * As of 13. April 2020, this branch wil never be triggered,
		 * but we keep it to prevent possible future bugs,
		 * and to make static code-checkers happy.
		 */
		return NULL;
	}
	/* Encryption (public payloads are stored as plain text) */
	if (flags & STEG_PUBLIC)
		memmove(encdata, data, datalen);	/* data == encdata with ECC */
	else
		for (j = 0; j < datalen; j++)
			encdata[j] = data[j] ^ arc4_getbyte(as);

	*len = datalen;

	return encdata;
}

u_char *
decode_data(u_char *encdata, int *len, struct arc4_stream *as, int flags)
{
	int i, j, enclen = *len, declen;
	u_char *data;

	if (!(flags & STEG_PUBLIC))
		for (j = 0; j < enclen; j++)
			encdata[j] = encdata[j] ^ arc4_getbyte(as);

	if (flags & STEG_ERROR) {
		u_int32_t inbits = 0, outbits = 0, etmp, dtmp;

		declen = enclen * DATABITS / CODEBITS;
		if (declen < 1) {
			*len = -1;
			return checkedmalloc(1);
		}
		data = checkedmalloc(declen * sizeof(u_char));

		etmp = dtmp = 0;
		for (i = 0, j = 0; i < enclen && j < declen; ) {
			while (outbits < CODEBITS) {
				if (i < enclen)
					etmp |= TDECODE(encdata + i, enclen)<< outbits;
				i++;
				outbits += 8;
			}
			dtmp |= (DECODE(etmp & CODEMASK) >>
				 (CODEBITS - DATABITS)) << inbits;
			inbits += DATABITS;
			etmp >>= CODEBITS;
			outbits -= CODEBITS;
			while (inbits >= 8) {
				data[j++] = dtmp & 0xff;
				dtmp >>= 8;
				inbits -= 8;
			}
		}

		i = data[declen -1];
		if (i > 2) {
			if (!(flags & STEG_PROBE))
				fprintf (stderr, "decode_data: padding is incorrect: %d\n",
					 i);
			*len = -1;
			return data;
		}
		for (j = i < declen ? i : -2; j >= 0; j--)
			if (data[declen - 1 - i + j] != j)
				break;
		if (j >= 0 || j == -2) {
			if (!(flags & STEG_PROBE))
				fprintf (stderr, "decode_data: padding is incorrect: %d\n",
					 i);
			*len = -1;
			return data;
		}

		declen -= i + 1;
		if (!(flags & STEG_PROBE))
			fprintf (stderr, "Decode: %d data after ECC: %d\n",
				 *len, declen);

	} else {
		data = checkedmalloc(enclen * sizeof(u_char));
		declen = enclen;
		memcpy (data, encdata, declen);
	}

	*len = declen;
	return data;
}

int
do_embed(bitmap *bitmap, u_char *filename, char *key, u_int klen,
	 config *cfg, stegres *result)
{
	iterator iter;
	struct arc4_stream as, tas;
	u_char *encdata, *data;
	int datalen, enclen;
	size_t correctlen;
	int j;

	/* Initialize random data stream */
	arc4_initkey(&as,  "Encryption", key, klen);
	tas = as;

	iterator_init(&iter, bitmap, key, klen);

	/* Encode the data for us */
	mmap_file((char *)filename, &data, &datalen);
	if (datalen == 0 || datalen > 0xffff) {
		ui_err(datalen == 0 ? "the message '%s' is empty\n" :
		    "the message '%s' is larger than 65535 bytes\n", filename);
		exit(1);
	}
	steg_data = datalen * 8;
	enclen = datalen;
	encdata = encode_data(data, &enclen, &tas, cfg->flags);
	if (cfg->flags & STEG_ERROR) {
		fprintf(stderr, "Encoded '%s' with ECC: %d bits, %d bytes\n",
			filename, enclen * 8, enclen);
		correctlen = enclen / 2 * 8;
	} else {
		fprintf(stderr, "Encoded '%s': %d bits, %d bytes\n",
			filename, enclen * 8, enclen);
		correctlen = enclen * 8;
	}
	if (bitmap->maxcorrect && correctlen > bitmap->maxcorrect) {
		fprintf(stderr, "steg_embed: "
			"message larger than correctable size %zu > %zu\n",
			correctlen, bitmap->maxcorrect);
		exit(1);
	}

	munmap_file(data, datalen);

	j = steg_find(bitmap, &iter, &as, cfg->siter, cfg->siterstart,
		      encdata, enclen, cfg->flags);
	if (j < 0) {
		ui_err("Failed to find embedding.\n");
		goto out;
	}

	*result = steg_embed(bitmap, &iter, &as, encdata, enclen, j,
			    cfg->flags | STEG_EMBED);
	if (result->error) {
		ui_err("The message does not fit with this seed.\n");
		j = -1;
	}

 out:
	free(encdata);

	return (j);
}

void
mmap_file(char *name, u_char **data, int *size)
{
	u_char *p;
#ifdef HAVE_MMAP
	int fd;
	struct stat fs;

	if ((fd = open(name, O_RDONLY, 0)) == -1) {
		fprintf(stderr, "Can not open %s\n", name);
		exit(1);
	}

	if (fstat(fd, &fs) == -1) {
		perror("fstat");
		exit(1);
	}

	if (fs.st_size > 0x7fffffff) {
		fprintf(stderr, "%s is too large\n", name);
		exit(1);
	}

	/* mmap() rejects a length of 0 */
	p = NULL;
	if (fs.st_size > 0 && (p = mmap(NULL, fs.st_size, PROT_READ, MAP_SHARED,
	    fd, 0)) == MAP_FAILED) {
		perror("mmap");
		exit(1);
	}
	close(fd);

	*data = p;
	*size = fs.st_size;
#else
	/* no mmap (Windows, ...): read the whole file with stdio */
	FILE *f;
	long n;

	if ((f = fopen(name, "rb")) == NULL) {
		fprintf(stderr, "Can not open %s\n", name);
		exit(1);
	}
	if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 0 ||
	    fseek(f, 0, SEEK_SET) != 0) {
		fprintf(stderr, "Can not determine the size of %s\n", name);
		exit(1);
	}
	p = checkedmalloc(n > 0 ? (size_t)n : 1);
	if (fread(p, 1, (size_t)n, f) != (size_t)n) {
		perror("fread");
		exit(1);
	}
	fclose(f);

	*data = p;
	*size = (int)n;
#endif /* HAVE_MMAP */
}

void
munmap_file(u_char *data, int len)
{
#ifdef HAVE_MMAP
	if (len > 0 && munmap(data, len) == -1) {
		perror("munmap");
		exit(1);
	}
#else
	free (data);
#endif /* HAVE_MMAP */
}

#ifdef VERSION
#define LARP_VERSION VERSION
#else
#define LARP_VERSION "unknown"
#endif

enum { OPT_COLOR = 256, OPT_NOCOLOR, OPT_NOFOIL, OPT_SIGNATURE, OPT_SIGN,
       OPT_VERIFY, OPT_KEYGEN, OPT_PUBLIC,
       OPT_LARPONLY, OPT_CLEAN, OPT_DRYRUN, OPT_WIPE, OPT_STRONG, OPT_CLASSIC };

/* set by `scan` for the copy of ourselves that examines one image */
#define SCAN_ENV	"LARPGUESS_SCAN_CHILD"

static const struct option longopts[] = {
	{ "help",       no_argument,       NULL, 'h' },
	{ "version",    no_argument,       NULL, 'V' },
	{ "menu",       no_argument,       NULL, 'M' },
	{ "color",      optional_argument, NULL, OPT_COLOR },
	{ "no-color",   no_argument,       NULL, OPT_NOCOLOR },
	{ "data",       required_argument, NULL, 'd' },
	{ "data2",      required_argument, NULL, 'D' },
	{ "retrieve",   no_argument,       NULL, 'r' },
	{ "extract",    no_argument,       NULL, 'r' },
	{ "key",        required_argument, NULL, 'k' },
	{ "key2",       required_argument, NULL, 'K' },
	{ "ecc",        no_argument,       NULL, 'e' },
	{ "ecc2",       no_argument,       NULL, 'E' },
	{ "start",      required_argument, NULL, 's' },
	{ "start2",     required_argument, NULL, 'S' },
	{ "iterations", required_argument, NULL, 'i' },
	{ "iterations2",required_argument, NULL, 'I' },
	{ "param",      required_argument, NULL, 'p' },
	{ "derive",     required_argument, NULL, 'x' },
	{ "mark",       no_argument,       NULL, 'm' },
	{ "stats",      no_argument,       NULL, 't' },
	{ "no-foil",    no_argument,       NULL, OPT_NOFOIL },
	{ "signature",  optional_argument, NULL, OPT_SIGNATURE },
	{ "sign",       required_argument, NULL, OPT_SIGN },
	{ "verify",     required_argument, NULL, OPT_VERIFY },
	{ "keygen",     required_argument, NULL, OPT_KEYGEN },
	{ "public",     no_argument,       NULL, OPT_PUBLIC },
	{ "larponly",   no_argument,       NULL, OPT_LARPONLY },
	{ "lo",         no_argument,       NULL, OPT_LARPONLY },
	{ "fourier",    no_argument,       NULL, 'f' },
	/* short long forms */
	{ "hp", no_argument, NULL, 'h' },
	{ "ver", no_argument, NULL, 'V' },
	{ "ui", no_argument, NULL, 'M' },
	{ "clr", optional_argument, NULL, OPT_COLOR },
	{ "nc", no_argument, NULL, OPT_NOCOLOR },
	{ "dat", required_argument, NULL, 'd' },
	{ "dat2", required_argument, NULL, 'D' },
	{ "ret", no_argument, NULL, 'r' },
	{ "pw", required_argument, NULL, 'k' },
	{ "pw2", required_argument, NULL, 'K' },
	{ "fix", no_argument, NULL, 'e' },
	{ "fix2", no_argument, NULL, 'E' },
	{ "st", required_argument, NULL, 's' },
	{ "st2", required_argument, NULL, 'S' },
	{ "it", required_argument, NULL, 'i' },
	{ "it2", required_argument, NULL, 'I' },
	{ "qual", required_argument, NULL, 'p' },
	{ "dx", required_argument, NULL, 'x' },
	{ "mk", no_argument, NULL, 'm' },
	{ "stat", no_argument, NULL, 't' },
	{ "nf", no_argument, NULL, OPT_NOFOIL },
	{ "sg", optional_argument, NULL, OPT_SIGNATURE },
	{ "sn", required_argument, NULL, OPT_SIGN },
	{ "vf", required_argument, NULL, OPT_VERIFY },
	{ "kg", required_argument, NULL, OPT_KEYGEN },
	{ "pub", no_argument, NULL, OPT_PUBLIC },
	{ "ft", no_argument, NULL, 'f' },
	/* cleaning, dry runs and wiping */
	{ "clean",   no_argument, NULL, OPT_CLEAN },
	{ "cln",     no_argument, NULL, OPT_CLEAN },
	{ "output",  required_argument, NULL, 'o' },
	{ "out",     required_argument, NULL, 'o' },
	{ "dry-run", no_argument, NULL, OPT_DRYRUN },
	{ "dr",      no_argument, NULL, OPT_DRYRUN },
	{ "classic", no_argument, NULL, OPT_CLASSIC },
	{ "csc",     no_argument, NULL, OPT_CLASSIC },
	{ "strong",  no_argument, NULL, OPT_STRONG },
	{ "stg",     no_argument, NULL, OPT_STRONG },
	{ "wipe",    no_argument, NULL, OPT_WIPE },
	{ "wp",      no_argument, NULL, OPT_WIPE },
	{ NULL, 0, NULL, 0 }
};

static void
print_version(FILE *f)
{
	ui_print(f, "{mag}{b}LarpGuess{/} %s {dim}- fork of OutGuess 0.4 "
	    "Universal Stego 1999-2021 Niels Provos and others{/}\n",
	    LARP_VERSION);
}

static void
help_opt(FILE *f, const char *flags, const char *desc)
{
	ui_print(f, "  {grn}%-26s{/} %s\n", flags, desc);
}


/* ---- friendly command words: hide / read / scan ---------------------- */

enum { VERB_NONE = 0, VERB_HIDE, VERB_READ, VERB_SCAN, VERB_HELP,
       VERB_VERSION, VERB_MENU, VERB_KEYGEN, VERB_SELFTEST, VERB_INFO,
       VERB_CLEAN, VERB_FINGERPRINT };

static int
parse_verb(const char *w)
{
	static const struct { const char *word; int verb; } tab[] = {
		{ "hide", VERB_HIDE },  { "embed", VERB_HIDE },
		{ "write", VERB_HIDE }, { "encode", VERB_HIDE },
		{ "read", VERB_READ },  { "extract", VERB_READ },
		{ "reveal", VERB_READ },{ "decode", VERB_READ },
		{ "show", VERB_READ },
		{ "scan", VERB_SCAN },  { "check", VERB_SCAN },
		{ "probe", VERB_SCAN }, { "detect", VERB_SCAN },
		{ "help", VERB_HELP },  { "version", VERB_VERSION },
		{ "menu", VERB_MENU },
		{ "keygen", VERB_KEYGEN },
		{ "selftest", VERB_SELFTEST },
		{ "info", VERB_INFO },  { "clean", VERB_CLEAN },
		{ "fingerprint", VERB_FINGERPRINT }, { "fp", VERB_FINGERPRINT },
		/* short forms */
		{ "i", VERB_INFO },     { "cl", VERB_CLEAN },
		{ "h", VERB_HIDE },     { "r", VERB_READ },
		{ "s", VERB_SCAN },     { "m", VERB_MENU },
		{ "v", VERB_VERSION },  { "hp", VERB_HELP },
		{ "kg", VERB_KEYGEN },  { "st", VERB_SELFTEST },
	};
	size_t i;

	for (i = 0; i < sizeof(tab) / sizeof(tab[0]); i++)
		if (!strcmp(w, tab[i].word))
			return tab[i].verb;
	return VERB_NONE;
}

/* temp file holding a literal message given to `hide`; removed at exit */
static char tmp_msg_path[512];
/* temp file holding message + stamp/signature trailer */
static char tmp_sig_path[512];
/* temp file holding the public-framed payload (--public) */
static char tmp_pub_path[512];
/* output file to remove again if the run fails half way */
static char *cleanup_path;

/* only ever delete ordinary files: never a device, pipe or directory */
static void
remove_regular(const char *path)
{
	struct stat st;

	if (stat(path, &st) == 0 && (st.st_mode & S_IFMT) == S_IFREG)
		remove(path);
}

/* The output is opened only once there is something to write, so a failed
 * run leaves an existing file alone and the input can be the output. */
static FILE *
open_output(char *path)
{
	FILE *f = fopen(path, "wb");

	if (f == NULL) {
		ui_err("Can't open output file '%s': %s\n", path, strerror(errno));
		exit(1);
	}
	cleanup_path = path;	/* removed again if we fail */
	return f;
}

/* a full disk or closed pipe must not look like success */
static void
finish_output(FILE *f)
{
	int bad = fflush(f) != 0 || ferror(f);

	if (f != stdout && fclose(f) != 0)
		bad = 1;
	if (bad) {
		ui_err("error while writing the output: %s\n", strerror(errno));
		exit(1);
	}
}

static int
same_file(const char *a, const char *b)
{
	struct stat sa, sb;

	if (!strcmp(a, b))
		return 1;
	return stat(a, &sa) == 0 && stat(b, &sb) == 0 && sa.st_ino != 0 &&
	    sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
}

/* the stamp comes from the image: keep terminal control sequences out */
static const char *
printable_stamp(const char *s)
{
	static char out[LGS_MAXSTAMP + 1];
	size_t i;

	for (i = 0; s[i] != '\0' && i < LGS_MAXSTAMP; i++) {
		unsigned char c = s[i];

		if (c < 32 || c == 127 ||
		    (c == 0xc2 && (unsigned char)s[i + 1] >= 0x80 &&
		    (unsigned char)s[i + 1] < 0xa0))
			c = '?';
		out[i] = c;
	}
	out[i] = '\0';
	return out;
}

static void
at_exit_cleanup(void)
{
	if (tmp_msg_path[0] != '\0')
		remove(tmp_msg_path);
	if (tmp_sig_path[0] != '\0')
		remove(tmp_sig_path);
	if (tmp_pub_path[0] != '\0')
		remove(tmp_pub_path);
	if (cleanup_path != NULL)
		remove_regular(cleanup_path);
}

/* `larpguess hide "some text" cover.jpg` -> use the text itself as message */
static char *
literal_message_file(const char *text)
{
	FILE *f;
	size_t len = strlen(text);

	if (lg_make_temp(tmp_msg_path, sizeof(tmp_msg_path), "larpguess-msg") != 0) {
		tmp_msg_path[0] = '\0';
		ui_err("can't create a temporary file for the message: %s\n",
		    strerror(errno));
		exit(1);
	}
	f = fopen(tmp_msg_path, "wb");
	if (f == NULL || fwrite(text, 1, len, f) != len || fclose(f) != 0) {
		ui_err("can't write the temporary message file\n");
		exit(1);
	}
	return tmp_msg_path;
}

/* Print a short, safe preview of extracted bytes. Returns 1 when the data
 * looks like text (>= 90% printable), 0 for binary. */
static int
print_preview(FILE *f, FILE *tmp, long size)
{
	char buf[61];
	size_t n, i, good = 0;
	int text;

	rewind(tmp);
	n = fread(buf, 1, sizeof(buf) - 1, tmp);
	for (i = 0; i < n; i++) {
		unsigned char c = buf[i];

		if (c == '\n' || c == '\r' || c == '\t') {
			buf[i] = ' ';
			good++;
		} else if (c >= 32 && c <= 126)
			good++;
		else
			buf[i] = '?';
	}
	buf[n] = '\0';
	text = n > 0 && good * 10 >= n * 9;
	if (text)
		ui_print(f, "    {dim}text:{/} \"%s\"%s\n", buf,
		    size > (long)n ? "..." : "");
	else
		ui_print(f, "    {dim}binary data, %ld bytes - may be a false positive "
		    "(wrong key?){/}\n", size);
	return text;
}

/*
 * Look for a --larponly payload made with this passphrase. Silent and safe on
 * any image, like public_retrieve(). Returns 0 and sets *out on success.
 */
static int
larp_retrieve(bitmap *bm, int flags, const char *pass, u_char **out,
    int *outlen)
{
	iterator liter;
	struct arc4_stream las, ltas;
	lgo_keys k;
	u_char *enc, *dec;
	size_t mlen;
	int len;

	flags |= STEG_PROBE;
	lgo_derive(pass, &k);
	arc4_initkey(&las, "Encryption", k.place, strlen(k.place));
	ltas = las;
	iterator_init(&liter, bm, k.place, strlen(k.place));

	enc = steg_retrieve(&len, bm, &liter, &las, flags);
	if (enc == NULL)
		return -1;
	dec = decode_data(enc, &len, &ltas, flags);
	free(enc);
	if (len <= 0 || lgo_open(&k, dec, (size_t)len, &mlen) != 0) {
		lgo_wipe(&k);
		free(dec);
		return -1;
	}
	lgo_wipe(&k);
	*out = dec;
	*outlen = (int)mlen;
	return 0;
}

/*
 * Look for a public (--public) payload: plain text, located with the fixed
 * key LGS_PUBLIC_KEY, framed and checksummed. Nothing is printed and nothing
 * can exit, so it is safe to call on any image to see whether it holds one.
 * Returns LGP_OK (*out = malloc'd payload without the frame, *outlen its
 * size), LGP_NOT_PUBLIC (nothing public here) or LGP_DAMAGED (a public frame
 * was found but it is truncated or fails its checksum).
 */
static int
public_retrieve(bitmap *bm, int flags, u_char **out, int *outlen)
{
	iterator piter;
	struct arc4_stream pas, ptas;
	const unsigned char *inner;
	size_t ilen;
	u_char *enc, *dec;
	int len, rc;

	flags |= STEG_PUBLIC | STEG_PROBE;
	arc4_initkey(&pas, "Encryption", LGS_PUBLIC_KEY, strlen(LGS_PUBLIC_KEY));
	ptas = pas;
	iterator_init(&piter, bm, LGS_PUBLIC_KEY, strlen(LGS_PUBLIC_KEY));

	enc = steg_retrieve(&len, bm, &piter, &pas, flags);
	if (enc == NULL)
		return LGP_NOT_PUBLIC;
	dec = decode_data(enc, &len, &ptas, flags);
	free(enc);
	if (len <= 0) {
		free(dec);
		return LGP_NOT_PUBLIC;
	}
	rc = lgs_pub_unwrap(dec, (size_t)len, &inner, &ilen);
	if (rc != LGP_OK) {
		free(dec);
		return rc;
	}
	memmove(dec, inner, ilen);
	*out = dec;
	*outlen = (int)ilen;
	return LGP_OK;
}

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
static void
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
	help_opt(f, "scan <image>...", "look for a hidden message (uses -k key)");
	help_opt(f, "", "also: embed/write, extract/reveal/show, check/detect");
	help_opt(f, "menu | help | version", "same as -M | -h | -V");
	help_opt(f, "h r s m v hp kg st",
	    "short: hide read scan menu version help keygen selftest");
	help_opt(f, "larp", "short name for larpguess (after install)");
	help_opt(f, "--nc --pub --vf ...",
	    "every long option has a short form: info/DOCUMENTATION.md");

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
	help_opt(f, "-m, --mark", "mark pixels that have been modified");
	help_opt(f, "-t, --stats", "collect statistic information");
	help_opt(f, "-F[+-], --no-foil", "statistical steganalysis foiling (default on)");
#ifdef FOURIER
	help_opt(f, "-f, --fourier", "fourier transform modified image");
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

/* report stamp and signature, and cut the trailer off the message */
static void
check_trailer(const u_char *data, int *datalen, const char *verify_path,
    int public_ok)
{
	lgs_info si;
	int signed_ = lgs_parse(data, (size_t)*datalen, &si);
	unsigned char want[ED_PUBLEN];
	char fp[32];

	if (verify_path != NULL) {
		int rc = lgs_load_public(verify_path, want);

		if (rc != 0) {
			ui_err(rc == -1 ? "can't open key file '%s': %s\n"
			    : "'%s' is not a LarpGuess public key%s\n",
			    verify_path, rc == -1 ? strerror(errno) : "");
			exit(1);
		}
	}
	if (public_ok)
		ui_print(stderr, "{cyn}Payload:{/} {yel}public{/} - plain text, "
		    "no passphrase%s\n", signed_ && si.has_sig ? "" :
		    " {dim}(unsigned: nobody vouches for the content){/}");
	if (signed_ && si.has_stamp)
		ui_print(stderr, "{cyn}Stamp:{/} %s\n", printable_stamp(si.stamp));
	if (signed_ && si.has_sig) {
		lgs_fingerprint(si.pub, fp, sizeof(fp));
		if (!si.valid) {
			ui_err("BAD signature (key %s): the message was altered "
			    "or the signature is forged\n", fp);
			exit(3);
		}
		if (verify_path != NULL && memcmp(si.pub, want, ED_PUBLEN) != 0) {
			ui_err("valid signature, but by key %s which is not %s\n",
			    fp, verify_path);
			exit(3);
		}
		if (verify_path != NULL)
			ui_print(stderr, "{grn}{b}Signature valid{/} - signed by %s "
			    "{dim}(matches %s){/}\n", fp, verify_path);
		else if (public_ok)
			/* anybody can write a public payload with a key of their own */
			ui_print(stderr, "{yel}Signature consistent{/} with the key inside "
			    "the image (%s), {b}author NOT verified{/}: that key proves "
			    "nothing about who signed. Use --verify <pub file>\n", fp);
		else
			ui_print(stderr, "{grn}Signature valid{/} - signed by key %s "
			    "{dim}(embedded key; use --verify <pub file> to pin the signer){/}\n", fp);
	} else if (verify_path != NULL) {
		ui_err("no signature found in the message\n");
		exit(3);
	}
	if (signed_)
		*datalen = (int)si.msglen;
}

/*
 * An unquoted name with spaces arrives as several arguments. Return them
 * joined if that names an existing, supported carrier and the first word
 * alone is not a file; otherwise NULL. Runs of spaces can't be recovered.
 */
static char *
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


/* ---- --clean, info, --dry-run, --wipe and `-` (stdin) ------------------- */

static const char *
handler_name(const handler *h)
{
	if (h == &jpg_handler)
		return "JPEG";
	if (h == &png_handler)
		return "PNG";
	return "PNM/PPM";
}

/* A cover we can't use: say what works, and why this one doesn't when we
 * know. Exits. */
static void
unsupported_format(const char *path)
{
	const char *e = strrchr(path, '.');
	const char *why = NULL;

	if (e != NULL) {
		e++;
		if (!strcasecmp(e, "webp"))
			why = "WebP needs its own codec, which LarpGuess does not include";
		else if (!strcasecmp(e, "heic") || !strcasecmp(e, "heif") ||
		    !strcasecmp(e, "avif"))
			why = "HEIC, HEIF and AVIF need an HEVC or AV1 codec, which LarpGuess "
			    "does not include";
		else if (!strcasecmp(e, "gif"))
			why = "GIF uses a palette, which can't carry the bits LarpGuess needs";
		else if (!strcasecmp(e, "bmp") || !strcasecmp(e, "tif") ||
		    !strcasecmp(e, "tiff"))
			why = "not supported yet; converting it to PNG first will work";
	}
	ui_err("can't use '%s': unsupported format\n", path);
	if (why != NULL)
		ui_info("%s\n", why);
	ui_info("supported covers: PNG, JPEG, PPM/PNM (images); TXT, MD (text); "
	    "MP3, M4A, MP4, M4V, MOV (audio and video)\n");
	exit(1);
}

/* `-` as the message: copy standard input into a temporary file */
static char *
stdin_message(void)
{
	char buf[8192];
	size_t n;
	FILE *f;

	if (lg_isatty(STDIN_FILENO))
		ui_info("reading the message from the terminal; end it with Ctrl-D\n");
	if (lg_make_temp(tmp_msg_path, sizeof(tmp_msg_path), "larpguess-msg") != 0) {
		tmp_msg_path[0] = '\0';
		ui_err("can't create a temporary file for the message: %s\n",
		    strerror(errno));
		exit(1);
	}
	f = fopen(tmp_msg_path, "wb");
	if (f == NULL) {
		ui_err("can't write the temporary message file\n");
		exit(1);
	}
	lg_set_binary(stdin);
	while ((n = fread(buf, 1, sizeof(buf), stdin)) > 0)
		if (fwrite(buf, 1, n, f) != n) {
			ui_err("can't write the temporary message file\n");
			exit(1);
		}
	if (fclose(f) != 0) {
		ui_err("can't write the temporary message file\n");
		exit(1);
	}
	return tmp_msg_path;
}

/* move a finished copy over its target; copy the bytes where rename() won't
 * replace (Windows). The copy is removed only after it is all written. */
static void
commit_file(const char *tmp, const char *target)
{
	char buf[8192];
	size_t n;
	FILE *in, *out;
	int bad = 0;

	if (rename(tmp, target) == 0)
		return;
	in = fopen(tmp, "rb");
	out = in != NULL ? fopen(target, "wb") : NULL;
	if (out == NULL) {
		ui_err("can't replace '%s': %s (the cleaned copy is '%s')\n", target,
		    strerror(errno), tmp);
		exit(1);
	}
	while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
		if (fwrite(buf, 1, n, out) != n) {
			bad = 1;
			break;
		}
	if (ferror(in) || fclose(out) != 0)
		bad = 1;
	fclose(in);
	if (bad) {
		ui_err("error while replacing '%s'; the cleaned copy is kept in '%s'\n",
		    target, tmp);
		exit(1);
	}
	remove(tmp);
}

/* 1 for a symbolic link (never on Windows builds) */
static int
is_symlink(const char *path)
{
#ifndef _WIN32
	struct stat st;

	return lstat(path, &st) == 0 && S_ISLNK(st.st_mode);
#else
	(void)path;
	return 0;
#endif
}

/* push a file's data to the disk, not just to the OS cache */
static int
sync_file(FILE *f)
{
	if (fflush(f) != 0)
		return -1;
#ifdef _WIN32
	return _commit(_fileno(f));
#else
	return fsync(fileno(f));
#endif
}

/* stat a file that --clean or --wipe will destroy data in: it must be a plain
 * file, or we would follow a link or write to a device. Exits otherwise. */
static void
plain_file(const char *what, const char *path, struct stat *st)
{
	if (is_symlink(path)) {
		ui_err("%s refused: '%s' is a symbolic link; name the real file\n",
		    what, path);
		exit(1);
	}
	if (stat(path, st) != 0) {
		ui_err("%s: can't open '%s': %s\n", what, path, strerror(errno));
		exit(1);
	}
	if ((st->st_mode & S_IFMT) != S_IFREG) {
		ui_err("%s refused: '%s' is not a regular file\n", what, path);
		exit(1);
	}
}

/* everything that can be checked about a --clean before anything is written */
static void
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
static void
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

/* info <file>: what kind of cover it is, how much it can carry, and whether
 * LarpGuess data can be seen without a key (only text, MP3 and MP4 can). */
static void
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

/* 1 when both files hold the same bytes */
static int
files_equal(const char *a, const char *b)
{
	FILE *fa = fopen(a, "rb"), *fb = fopen(b, "rb");
	unsigned char ba[4096], bb[4096];
	int same = 0;

	if (fa != NULL && fb != NULL) {
		for (;;) {
			size_t na = fread(ba, 1, sizeof(ba), fa);
			size_t nb = fread(bb, 1, sizeof(bb), fb);

			if (na != nb || memcmp(ba, bb, na) != 0)
				break;
			if (na == 0) {
				same = 1;
				break;
			}
		}
	}
	if (fa != NULL)
		fclose(fa);
	if (fb != NULL)
		fclose(fb);
	return same;
}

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
static void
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

/* hide into / read from a text, audio or video file */
static void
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

int
main(int argc, char **argv)
{
	char *progname;
	FILE *fin = stdin, *fout = stdout;
	image *image;
	handler *srch = NULL, *dsth = NULL;
	char *param = NULL;
	unsigned char *encdata;
	bitmap bitmap;	/* Extracted bits that we may modify */
	iterator iter;
	int j, ch, derive = 0;
	stegres cumres, tmpres;
	config cfg1, cfg2;
	u_char *data = NULL, *data2 = NULL;
	int datalen;
	char *key = "Default key", *key2 = NULL;
	struct arc4_stream as, tas;
	char mark = 0, doretrieve = 0;
	char doerror = 0, doerror2 = 0;
	char *cp, *envkey;
	int extractonly = 0, foil = 1;
	int dohelp = 0, doversion = 0, domenu = 0;
	int verb = VERB_NONE, doscan = 0, scan_child = 0, single_ok = 0;
	int nfound = 0, scan_variant = 0, scan_variants = 1;
	char defout[1024];
	char *outpath = NULL, *hidden_args[3];
	char *sig_text = NULL, *sign_path = NULL, *verify_path = NULL;
	char *keygen_name = NULL;
	int dosig = 0, dopublic = 0, key_given = 0, public_ok = 0;
	int dolarp = 0, larp_ok = 0;
	int doinfo = 0, doclean = 0, dryrun = 0, dowipe = 0, dostrong = 0, doclassic = 0;
	char *clean_out = NULL;
	const char *wipe_msg = NULL;	/* the message file as typed, before framing */
	const char *wipe_key = NULL;	/* the passphrase as typed, before key derivation */
	lgo_keys lk;
	int scan_saved_fd = -1;
	char **orig_argv;
#ifdef FOURIER
	char dofourier = 0;
#endif /* FOURIER */

	progname = argv[0];
	steg_stat = 0;
	lg_term_init();

	/* `scan` runs this program again for every image; keep the arguments
	 * as they were typed (getopt reorders them below) */
	orig_argv = checkedmalloc((argc + 1) * sizeof(*orig_argv));
	memcpy(orig_argv, argv, (argc + 1) * sizeof(*orig_argv));

	memset(&cfg1, 0, sizeof(cfg1));
	memset(&cfg2, 0, sizeof(cfg2));

	envkey = getenv("LARPGUESS_KEY");
	if (envkey != NULL && *envkey != '\0')
		key = envkey;

	if (argc == 1 && lg_isatty(STDIN_FILENO) && lg_isatty(STDERR_FILENO))
		domenu = 1;

	cp = (char *)lg_basename(argv[0]);
	if (!strcmp("larpguess-extract", cp)) {
		extractonly = 1;
		doretrieve = 1;
		argv++;
		argc--;
		goto aftergetop;
	}

	/* friendly command word: larpguess hide|read|scan ... */
	if (argc >= 2 && argv[1][0] != '-' &&
	    (verb = parse_verb(argv[1])) != VERB_NONE) {
		argv[1] = argv[0];
		argv++;
		argc--;
		domenu = 0;
		switch (verb) {
		case VERB_HELP:    dohelp = 1; break;
		case VERB_VERSION: doversion = 1; break;
		case VERB_MENU:    domenu = 1; break;
		case VERB_READ:    doretrieve = 1; single_ok = 1; break;
		case VERB_SCAN:    doretrieve = 1; doscan = 1; break;
		case VERB_SELFTEST: {
			int bad = lgs_selftest();

			if (!bad && lg_strong_selftest() != 0)
				bad = -2;

			if (bad) {
				ui_err("crypto self-test FAILED (%d)\n", bad);
				exit(1);
			}
			ui_print(stdout, "{grn}crypto self-test passed{/} {dim}(SHA-512, Ed25519, Argon2id, ChaCha20-Poly1305){/}\n");
			exit(0);
		}
		case VERB_FINGERPRINT: {
			unsigned char pub[ED_PUBLEN];
			char fp[128];

			if (argc != 2 || lgs_load_public(argv[1], pub) != 0) {
				ui_err("usage: %s fingerprint <key.pub> (a LarpGuess "
				    "public key file)\n", progname);
				exit(1);
			}
			lgs_fingerprint(pub, fp, sizeof(fp));
			printf("%s\n", fp);
			exit(0);
		}
		case VERB_INFO:
			doinfo = 1;
			break;
		case VERB_CLEAN:
			doclean = 1;
			break;
		case VERB_KEYGEN:
			if (argc >= 2)
				keygen_name = argv[1];
			else {
				ui_err("usage: %s keygen <name>\n", progname);
				exit(1);
			}
			break;
		}
	}
	atexit(at_exit_cleanup);

	/* read command line arguments */
	while ((ch = getopt_long(argc, argv, "hVMeErmftp:s:S:i:I:k:d:D:K:x:F:o:",
	    longopts, NULL)) != -1)
		switch (ch) {
		case 'h':
			dohelp = 1;
			break;
		case 'V':
			doversion = 1;
			break;
		case 'M':
			domenu = 1;
			break;
		case OPT_COLOR: {
			int mode = ui_parse_mode(optarg);

			if (mode < 0) {
				ui_err("invalid --color value '%s' "
				    "(use auto, always or never)\n", optarg);
				exit(1);
			}
			ui_set_mode(mode);
			break;
		}
		case OPT_NOCOLOR:
			ui_set_mode(UI_COLOR_NEVER);
			break;
		case OPT_SIGNATURE:
			dosig = 1;
			sig_text = optarg;	/* NULL: default stamp */
			break;
		case OPT_SIGN:
			sign_path = optarg;
			break;
		case OPT_VERIFY:
			verify_path = optarg;
			break;
		case OPT_KEYGEN:
			keygen_name = optarg;
			break;
		case OPT_PUBLIC:
			dopublic = 1;
			break;
		case OPT_LARPONLY:
			dolarp = 1;
			break;
		case 'o':
			clean_out = optarg;
			break;
		case OPT_CLEAN:
			doclean = 1;
			break;
		case OPT_DRYRUN:
			dryrun = 1;
			break;
		case OPT_STRONG:	/* a --larponly variant */
			dostrong = 1;
			dolarp = 1;
			break;
		case OPT_CLASSIC:
			doclassic = 1;
			break;
		case OPT_WIPE:
			dowipe = 1;
			break;
		case OPT_NOFOIL:
			foil = 0;
			break;
		case 'F':
			if (optarg[0] == '-')
				foil = 0;
			break;
		case 'k':
			key = optarg;
			key_given = 1;
			break;
		case 'K':
			key2 = optarg;
			break;
		case 'p':
			param = optarg;
			break;
		case 'x':
			derive = atoi(optarg);
			break;
		case 'i':
			cfg1.siter = atoi(optarg);
			break;
		case 'I':
			cfg2.siter = atoi(optarg);
			break;
		case 'r':
			doretrieve = 1;
			break;
		case 't':
			steg_stat++;
			break;
		case 's':
			cfg1.siterstart = atoi(optarg);
			break;
		case 'S':
			cfg2.siterstart = atoi(optarg);
			break;
#ifdef FOURIER
		case 'f':
			dofourier = 1;
			break;
#endif /* FOURIER */
		case 'm':
			mark = 1; /* Mark bytes we modified with 255 */
			break;
		case 'd':
			data = (u_char *)optarg;
			break;
		case 'D':
			data2 = (u_char *)optarg;
			break;
		case 'e':
			doerror = 1;
			break;
		case 'E':
			doerror2 = 1;
			break;
		default:
			ui_err("try '%s --help' for usage\n", progname);
			exit(1);
		}

	if (data != NULL && strcmp((char *)data, "-") == 0)
		data = (u_char *)stdin_message();

	if (dohelp) {
		print_help(stdout, progname);
		exit(0);
	}
	if (doversion) {
		print_version(stdout);
		exit(0);
	}
	if (domenu) {
		menu_run(lg_self_path(progname));
		exit(0);
	}

	if (keygen_name != NULL) {
		char fp[32];

		if (lgs_keygen(keygen_name, fp, sizeof(fp)) != 0) {
			ui_err("can't create the key pair '%s': %s\n", keygen_name,
			    strerror(errno));
			exit(1);
		}
		ui_print(stdout, "{grn}{b}created{/} %s.key {dim}(secret - keep it private){/}\n"
		    "        %s.pub {dim}(public - share it){/}\n"
		    "{b}fingerprint{/} %s\n", keygen_name, keygen_name, fp);
		exit(0);
	}

	argc -= optind;
	argv += optind;

	if (clean_out != NULL && !doclean) {
		ui_err("-o only applies to clean\n");
		exit(1);
	}
	if (doinfo || doclean) {
		int i;

		if (doinfo && doclean) {
			ui_err("use either info or --clean, not both\n");
			exit(1);
		}
		/* `hide a.png b.png --clean` must not clean (and replace) anything */
		if ((verb != VERB_NONE && verb != VERB_INFO && verb != VERB_CLEAN) ||
		    doretrieve || data != NULL || dosig || sign_path != NULL ||
		    dryrun || dowipe) {
			ui_err("%s can't be combined with hide, read or signing options\n",
			    doinfo ? "info" : "--clean");
			exit(1);
		}
		if (argc < 1 || (clean_out != NULL && argc != 1)) {
			ui_err("usage: %s %s\n", progname, doinfo ? "info <file>..." :
			    "clean <file>...   or   clean <file> -o <output>");
			exit(1);
		}
		if (doclean)
			for (i = 0; i < argc; i++)	/* check all before touching any */
				clean_check(argv[i], clean_out);
		for (i = 0; i < argc; i++)
			if (doinfo)
				info_run(argv[i], param);
			else
				clean_run(argv[i], clean_out, param);
		exit(0);
	}

	{
		/* hide <message> <cover words...>, or read <file words...> */
		int skip = (verb == VERB_HIDE && data == NULL) ? 1 : 0;
		char *name;

		if ((verb == VERB_HIDE || verb == VERB_READ) &&
		    argc - skip >= 2 &&
		    (name = join_name(argv + skip, argc - skip)) != NULL) {
			argv[skip] = name;
			argc = skip + 1;
			argv[argc] = NULL;
		}
	}

	if (verb == VERB_HIDE && !dohelp && !doversion && !domenu) {
		/* hide --signature <cover> <out>: a stamp, no message text */
		int stamp_only = data == NULL && (dosig || sign_path != NULL) &&
		    argc == 2 &&
		    (blob_type(argv[0]) || get_handler(argv[0]) != NULL) &&
		    (blob_type(argv[1]) || get_handler(argv[1]) != NULL);

		if (data == NULL && !stamp_only && argc >= 2 && argc <= 3) {
			/* hide <message|text> <cover> [out] */
			FILE *probe;

			if (strcmp(argv[0], "-") == 0)
				data = (u_char *)stdin_message();
			else if ((probe = fopen(argv[0], "rb")) != NULL) {
				fclose(probe);
				data = (u_char *)argv[0];
			} else
				data = (u_char *)literal_message_file(argv[0]);
			argv++;
			argc--;
		}
		if (data != NULL && argc == 1) {
			/* hide <cover>: invent an output name, cover-hidden.ext */
			char *dot = strrchr(argv[0], '.');
			const char *slash = lg_basename(argv[0]);

			if (dot == NULL || dot < slash) {
				ui_err("name the output file: %s hide <message> "
				    "<cover> <output>\n", progname);
				exit(1);
			}
			snprintf(defout, sizeof(defout), "%.*s-hidden%s",
			    (int)(dot - argv[0]), argv[0], dot);
			hidden_args[0] = argv[0];
			hidden_args[1] = defout;
			hidden_args[2] = NULL;
			argv = hidden_args;
			argc = 2;
		}
		if (data == NULL || argc != 2) {
			ui_err("usage: %s hide <message file or text> <cover image> "
			    "[output image]\n", progname);
			ui_info("put names with spaces in quotes: "
			    "\"My Song.mp3\"\n");
			exit(1);
		}
	}

	if (dopublic && (key_given || key2 != NULL || data2 != NULL)) {
		ui_err("--public stores a plain text payload that needs no passphrase; "
		    "it cannot be combined with %s\n",
		    key_given ? "-k" : (key2 != NULL ? "-K" : "-D"));
		exit(1);
	}

	/* No passphrase: hide a public message, unless an option needs the
	 * older default-key format or --classic asks for it. */
	if (!doretrieve && (data != NULL || dosig || sign_path != NULL) &&
	    !dopublic && !key_given && !(envkey != NULL && *envkey != '\0')) {
		if (dostrong) {
			ui_err("--strong needs a passphrase (-k)\n");
			exit(1);
		}
		if (!doclassic && !dolarp && key2 == NULL && data2 == NULL &&
		    cfg1.siter == 0 && cfg1.siterstart == 0) {
			struct stat st;

			/* the public frame would hide the fact that there is
			 * nothing to say */
			if (data != NULL && stat((char *)data, &st) == 0 &&
			    st.st_size == 0 && !dosig && sign_path == NULL) {
				ui_err("the message is empty\n");
				exit(1);
			}
			dopublic = 1;
			ui_warn("no passphrase: hiding a public message that anyone "
			    "with LarpGuess can read (-k KEY encrypts it)\n");
		} else
			ui_warn("no passphrase: the built-in default key is used, "
			    "so anyone with LarpGuess can read this (use -k)\n");
	}
	if (doclassic && dopublic) {
		ui_err("--classic and --public can't be combined\n");
		exit(1);
	}
	wipe_msg = (const char *)data;
	wipe_key = key;
	if (dryrun && (doretrieve || data == NULL)) {
		ui_err("--dry-run applies to hide only\n");
		exit(1);
	}
	if (dowipe) {
		if (doretrieve || data == NULL || argc != 2 || dryrun) {
			ui_err("--wipe needs: %s hide <message> <cover> <output> "
			    "--wipe -k KEY\n", progname);
			exit(1);
		}
		if (!key_given && !(envkey != NULL && *envkey != '\0') &&
		    !dopublic && !dolarp) {
			ui_err("--wipe needs -k KEY, --public or --lo, so the output "
			    "can be read back before the original is destroyed\n");
			exit(1);
		}
		if (same_file(argv[0], argv[1])) {
			ui_err("--wipe refused: the cover and the output are the same "
			    "file\n");
			exit(1);
		}
		{
			struct stat st;

			plain_file("--wipe", argv[0], &st);
			if (st.st_nlink > 1) {
				ui_err("--wipe refused: '%s' has other hard links, which "
				    "would be overwritten too\n", argv[0]);
				exit(1);
			}
			if (is_symlink(argv[1]) || stat(argv[1], &st) == 0)
				plain_file("--wipe", argv[1], &st);
			if (same_file(wipe_msg, argv[1])) {
				ui_err("--wipe refused: the output would replace the "
				    "message file\n");
				exit(1);
			}
		}
		if (data2 != NULL || key2 != NULL || doerror || doerror2 || mark ||
		    dosig || sign_path != NULL || verify_path != NULL ||
		    param != NULL || derive != 0 || cfg1.siter != 0 ||
		    cfg1.siterstart != 0) {
			ui_err("--wipe can't be combined with -D, -K, -e, -E, -m, -p, -x, "
			    "-i, -s, --signature, --sign or --verify\n");
			exit(1);
		}
	}

	if (argc >= 1 && !doscan && blob_type(argv[0])) {
		if (data2 != NULL || doerror || mark) {
			ui_err("-D, -e and -m only work with image covers\n");
			exit(1);
		}
		if (!doretrieve && !dopublic)
			dolarp = 1;
	}

	if (dolarp && (dopublic || key2 != NULL || data2 != NULL)) {
		ui_err("--larponly can't be combined with %s\n",
		    dopublic ? "--public" : (key2 != NULL ? "-K" : "-D"));
		exit(1);
	}
	if (!doretrieve && data2 != NULL && key2 == NULL) {
		ui_err("-D needs a passphrase for the second message (-K)\n");
		exit(1);
	}
	if (!doretrieve && data2 == NULL && key2 != NULL)
		ui_warn("-K is ignored without -D\n");

	if (!doretrieve && (dosig || sign_path != NULL)) {
		unsigned char seed[ED_SEEDLEN], *msg = NULL, *payload;
		unsigned char *mapped = NULL;
		const char *err = NULL;
		size_t plen;
		int mlen = 0;
		FILE *tf;

		if (sign_path != NULL) {
			int rc = lgs_load_secret(sign_path, seed);

			if (rc != 0) {
				ui_err(rc == -1 ? "can't open key file '%s': %s\n"
				    : "'%s' is not a LarpGuess secret key%s\n",
				    sign_path, rc == -1 ? strerror(errno) : "");
				exit(1);
			}
		}
		if (data != NULL) {
			mmap_file((char *)data, &mapped, &mlen);
			msg = mapped;
		} else if (sign_path != NULL && !dosig) {
			ui_err("nothing to sign: give a message with -d\n");
			exit(1);
		}
		payload = lgs_build(msg, (size_t)mlen,
		    dosig ? (sig_text ? sig_text : LGS_DEFAULT_STAMP) : NULL,
		    sign_path ? seed : NULL, &plen, &err);
		memset(seed, 0, sizeof(seed));
		if (mapped != NULL)
			munmap_file(mapped, mlen);
		if (payload == NULL) {
			ui_err("%s\n", err);
			exit(1);
		}
		if (lg_make_temp(tmp_sig_path, sizeof(tmp_sig_path), "larpguess-sig") != 0) {
			tmp_sig_path[0] = '\0';
			ui_err("can't create a temporary file: %s\n", strerror(errno));
			exit(1);
		}
		tf = fopen(tmp_sig_path, "wb");
		if (tf == NULL || fwrite(payload, 1, plen, tf) != plen ||
		    fclose(tf) != 0) {
			ui_err("can't write the temporary payload file\n");
			exit(1);
		}
		free(payload);
		data = (u_char *)tmp_sig_path;
		ui_print(stderr, "{cyn}Signature:{/} %s%s%s\n",
		    dosig ? "stamp " : "", dosig ? (sig_text ? sig_text : LGS_DEFAULT_STAMP) : "",
		    sign_path ? (dosig ? " + Ed25519 signature" : "Ed25519 signature") : "");
	}

	if (!doretrieve && dolarp && data != NULL) {
		unsigned char *mapped = NULL, *sealed;
		const char *err = NULL;
		size_t slen;
		int mlen = 0;
		FILE *tf;

		lgo_derive(key, &lk);
		mmap_file((char *)data, &mapped, &mlen);
		sealed = dostrong ?
		    lgo_seal_strong(&lk, mapped, (size_t)mlen, &slen, &err) :
		    lgo_seal(&lk, mapped, (size_t)mlen, &slen, &err);
		munmap_file(mapped, mlen);
		if (sealed == NULL) {
			ui_err("%s\n", err);
			exit(1);
		}
		if (lg_make_temp(tmp_pub_path, sizeof(tmp_pub_path), "larpguess-only") != 0) {
			tmp_pub_path[0] = '\0';
			ui_err("can't create a temporary file: %s\n", strerror(errno));
			exit(1);
		}
		tf = fopen(tmp_pub_path, "wb");
		if (tf == NULL || fwrite(sealed, 1, slen, tf) != slen ||
		    fclose(tf) != 0) {
			ui_err("can't write the temporary payload file\n");
			exit(1);
		}
		free(sealed);
		data = (u_char *)tmp_pub_path;
		ui_print(stderr, "{cyn}Payload:{/} {yel}larponly{/}\n");
		if (strcmp(key, "Default key") == 0)
			ui_print(stderr, "{dim}(no -k: anyone with LarpGuess can read it){/}\n");
		key = lk.place;
	}

	if (!doretrieve && dopublic && data != NULL) {
		/* frame the payload as "LGP1" + payload + CRC-32; it is then
		 * hidden as plain text with the fixed public key */
		unsigned char *mapped = NULL, *framed;
		const char *err = NULL;
		size_t flen;
		int mlen = 0;
		FILE *tf;

		mmap_file((char *)data, &mapped, &mlen);
		framed = lgs_pub_wrap(mapped, (size_t)mlen, &flen, &err);
		munmap_file(mapped, mlen);
		if (framed == NULL) {
			ui_err("%s\n", err);
			exit(1);
		}
		if (lg_make_temp(tmp_pub_path, sizeof(tmp_pub_path), "larpguess-pub") != 0) {
			tmp_pub_path[0] = '\0';
			ui_err("can't create a temporary file: %s\n", strerror(errno));
			exit(1);
		}
		tf = fopen(tmp_pub_path, "wb");
		if (tf == NULL || fwrite(framed, 1, flen, tf) != flen ||
		    fclose(tf) != 0) {
			ui_err("can't write the temporary payload file\n");
			exit(1);
		}
		free(framed);
		data = (u_char *)tmp_pub_path;
		key = LGS_PUBLIC_KEY;
		cfg1.flags |= STEG_PUBLIC;
		ui_print(stderr, "{cyn}Payload:{/} {yel}public{/} - plain text, no passphrase; "
		    "anyone can read it%s\n", sign_path != NULL ? "" :
		    " {dim}(unsigned: use --sign so readers can check the author){/}");
	}

	if (doscan) {
		if (argc < 1) {
			ui_err("usage: %s scan [-k key] <image>...\n", progname);
			exit(1);
		}
		scan_variants = doerror ? 1 : 2;	/* plain, then error-correcting */

		/* We are the child of a `scan`: look at one image only, as a
		 * quiet `read`. The parent says which image and variant. */
		if ((cp = getenv(SCAN_ENV)) != NULL && *cp != '\0') {
			int sk = -1, sv = 0;

			if (sscanf(cp, "%d,%d", &sk, &sv) == 2 && sk >= 0 &&
			    sk < argc) {
				scan_child = 1;
				argv += sk;
				argc = 1;
				if (doerror || sv == 1)
					doerror = 1;
			}
		}
	}

 aftergetop:
	if (doscan && !scan_child) {
		int k;

		fflush(NULL);
		for (k = 0; k < argc; k++) {
			int found = 0;

			if (get_handler(argv[k]) == NULL) {
				ui_print(stderr, "{yel}skip{/}  %s {dim}(not a JPEG/PNG/PNM image){/}\n",
				    argv[k]);
				continue;
			}
			for (scan_variant = 0; scan_variant < scan_variants && !found;
			    scan_variant++) {
				char spec[32];
				int rc;

				/* run ourselves again as a quiet `read` of this file */
				snprintf(spec, sizeof(spec), "%d,%d", k, scan_variant);
				lg_setenv(SCAN_ENV, spec);
				rc = lg_spawn_wait(lg_self_path(progname), orig_argv);
				lg_unsetenv(SCAN_ENV);
				if (rc < 0) {
					ui_err("could not run %s: %s\n", progname,
					    strerror(errno));
					exit(1);
				}
				if (rc == 0)
					found = 1;
			}
			if (found)
				nfound++;
			else
				ui_print(stderr, "{dim}none{/}  %s {dim}(no message with this key){/}\n",
				    argv[k]);
		}
		exit(nfound ? 0 : 1);
	}

	if ((argc != 2 && argc != 0 && !(argc == 1 && (single_ok || scan_child))) ||
	    (extractonly && argc != 2) ||
	    (!doretrieve && !extractonly && data == NULL)) {
		if (!doretrieve && !extractonly && data == NULL && argc == 0)
			ui_err("nothing to do: give a message with -d or use -r "
			    "to extract\n");
		else
			ui_err("expected <input file> and <output file>\n");
		ui_info("try '%s --help' for usage\n", progname);
		exit(1);
	}

	if (argc >= 1 && !doscan && !extractonly && blob_type(argv[0])) {
		if (!doretrieve && blob_type(argv[1]) != blob_type(argv[0])) {
			ui_err("the output must be the same kind of file as the "
			    "cover\n");
			exit(1);
		}
		if (doretrieve && argc == 2 && same_file(argv[0], argv[1])) {
			ui_err("refusing to overwrite the cover with the "
			    "extracted message\n");
			exit(1);
		}
		blob_run(blob_type(argv[0]), argv, argc,
		    doretrieve ? NULL : (const char *)data, key, verify_path,
		    dopublic, !dopublic && (dolarp || key_given ||
		    (envkey != NULL && *envkey != '\0')), dryrun);
		if (dowipe)
			wipe_cover(lg_self_path(progname), wipe_msg, argv[0],
			    argv[1], wipe_key, dopublic, dolarp);
		return 0;
	}

	if (argc >= 1) {
		srch = get_handler(argv[0]);
		if (srch == NULL) {
			unsupported_format(argv[0]);
		}
		if (!doretrieve) {
			dsth = get_handler(argv[1]);
			if (dsth == NULL) {
				unsupported_format(argv[1]);
			}
		}
		fin = fopen(argv[0], "rb");
		if (fin == NULL) {
			ui_err("Can't open input file '%s': ", argv[0]);
			perror("fopen");
			exit(1);
		}
		if (argc == 2) {
			if (doretrieve && same_file(argv[0], argv[1])) {
				ui_err("refusing to overwrite the image with the "
				    "extracted message\n");
				exit(1);
			}
			outpath = argv[1];
		} else if (scan_child) {
			fout = lg_tmpfile();
			if (fout == NULL)
				exit(1);
			scan_saved_fd = lg_dup(STDERR_FILENO);
			if (freopen(LG_DEVNULL, "w", stderr) == NULL)
				exit(1);
		} else {
			fout = stdout;
			if (!lg_isatty(STDOUT_FILENO))
				lg_set_binary(stdout);
		}
	} else {
		fin = stdin;
		fout = stdout;
		/* PPM filter: raw bytes in, raw bytes out */
		lg_set_binary(stdin);
		lg_set_binary(stdout);

		srch = dsth = get_handler(".ppm");
	}

	/* Initialize Golay-Tables for 12->23 bit error correction */
	if (doerror || doerror2) {
		fprintf(stderr, "Initialize encoding/decoding tables\n");
		init_golay();
	}

	ui_print(stderr, "{cyn}Reading{/} %s....\n", argc > 0 ? argv[0] : "(stdin)");
	image = srch->read(fin);

	if (extractonly) {
		int bits;
		/* Wen extracting get the bitmap from the source handler */
		srch->get_bitmap(&bitmap, image, STEG_RETRIEVE);

		fprintf(stderr, "Writing %d bits\n", bitmap.bits);
		if (outpath != NULL)
			fout = open_output(outpath);
		bits = (int)lg_htonl((u_int32_t)bitmap.bits);
		fwrite(&bits, 1, sizeof(int), fout);
		fwrite(bitmap.bitmap, bitmap.bytes, sizeof(char), fout);
		if (fflush(fout) != 0 || ferror(fout)) {
			ui_err("error while writing the output\n");
			exit(1);
		}
		cleanup_path = NULL;
		exit (0);
	} else if (doretrieve)
		/* Wen extracting get the bitmap from the source handler */
		srch->get_bitmap(&bitmap, image, STEG_RETRIEVE);
	else {
		/* Initialize destination data handler */
		dsth->init(param);
		/* When embedding the destination format determines the bits */
		dsth->get_bitmap(&bitmap, image, 0);
	}
	ui_print(stderr, "{cyn}Extracting usable bits:{/}   %d bits\n", bitmap.bits);

	if (doerror)
		cfg1.flags |= STEG_ERROR;

	if (!doretrieve) {
		if (mark)
			cfg1.flags |= STEG_MARK;
		if (foil) {
			dsth->preserve(&bitmap, -1);
			if (bitmap.maxcorrect)
				fprintf(stderr,
					"Correctable message size: %zu bits, %0.2f%%\n",
					bitmap.maxcorrect,
					(float)100*bitmap.maxcorrect/bitmap.bits);
		}

		if (do_embed(&bitmap, data, key, strlen(key), &cfg1, &cumres) < 0) {
			ui_err("nothing was written: use a larger image, a smaller "
			    "message or another passphrase\n");
			exit(1);
		}

		if (key2 && data2) {
			char *derivekey;
			size_t dlen = strlen(key2) + 16;
			int i;

			/* Flags from first configuration are being copied */
			cfg2.flags = cfg1.flags;
			if (doerror2)
				cfg2.flags |= STEG_ERROR;
			else
				cfg2.flags &= ~STEG_ERROR;

			derivekey = checkedmalloc(dlen);
			for (j = -1, i = 0; i <= derive && j < 0; i++) {
				/* the first try is the key itself, in full */
				if (i == 0)
					snprintf(derivekey, dlen, "%s", key2);
				else
					snprintf(derivekey, dlen, "%s%d", key2, i);

				j = do_embed(&bitmap, data2,
					     derivekey, strlen(derivekey),
					     &cfg2, &tmpres);
			}
			free(derivekey);

			if (j < 0) {
				ui_err("Failed to find embedding.\n");
				exit (1);
			}

			cumres.changed += tmpres.changed;
			cumres.bias += tmpres.bias;
		}

		if (foil) {
			int i, count;
			double mean, dev;
			int n;
			u_char cbit;
			u_char *pbits = bitmap.bitmap;
			signed char *bdata = bitmap.data;
			u_char *plocked = bitmap.locked;

			memset(steg_offset, 0, sizeof(steg_offset));
			steg_foil = steg_foilfail = 0;

			for (i = 0; i < bitmap.bits; i++) {
				if (!TEST_BIT(plocked, i))
					continue;

				cbit = TEST_BIT(pbits, i) ? 1 : 0;

				if (cbit == (bdata[i] & 0x01))
					continue;

				n = bitmap.preserve(&bitmap, i);
				if (n > 0) {
					/* Actual modificaton */
					n = abs(n - i);
					if (n > MAX_SEEK)
						n = MAX_SEEK;

					steg_offset[n - 1]++;
				}
			}

			/* Indicates that we are done with the image */
			bitmap.preserve(&bitmap, bitmap.bits);

			/* Calculate statistics */
			count = 0;
			mean = 0;
			for (i = 0; i < MAX_SEEK; i++) {
				count += steg_offset[i];
				mean += steg_offset[i] * (i + 1);
			}
			if (count > 0)
				mean /= count;

			dev = 0;
			for (i = 0; i < MAX_SEEK; i++) {
				const double sq = (i + 1 - mean) * (i + 1 - mean);
				dev += steg_offset[i] * sq;
			}

			fprintf(stderr, "Foiling statistics: "
				"corrections: %d, failed: %d, "
				"offset: %f +- %f\n",
				steg_foil, steg_foilfail,
				mean, count > 1 ? sqrt(dev / (count - 1)) : 0.0);
		}

		ui_print(stderr, "{grn}{b}Total bits changed:{/} %d (change %d + bias %d)\n",
			cumres.changed + cumres.bias,
			cumres.changed, cumres.bias);
		if (dryrun) {
			ui_print(stderr, "{grn}dry run:{/} the message fits; nothing "
			    "was written\n");
			exit(0);
		}
		fprintf(stderr, "Storing bitmap into data...\n");
		dsth->put_bitmap (image, &bitmap, cfg1.flags);

#ifdef FOURIER
		if (dofourier)
			fft_image(image->x, image->y, image->depth,
				  image->img);
#endif /* FOURIER */

		ui_print(stderr, "{grn}Writing{/} %s....\n", argc > 1 ? argv[1] : "(stdout)");
		if (outpath != NULL)
			fout = open_output(outpath);
		dsth->write(fout, image);
		finish_output(fout);
	} else {
		/*
		 * Public payloads need no passphrase. With --public only they
		 * are looked for; with no -k/$LARPGUESS_KEY they are tried
		 * first and the classic default-key path is the fallback.
		 * With a passphrase only the classic (encrypted) path runs.
		 */
		if (!dolarp && (dopublic || !(key_given ||
		    (envkey != NULL && *envkey != '\0')))) {
			int prc = public_retrieve(&bitmap, cfg1.flags, &data,
			    &datalen);

			if (prc == LGP_DAMAGED) {
				ui_err("damaged public payload: it is truncated or its "
				    "checksum does not match (the image was altered or "
				    "recompressed?)\n");
				exit(1);
			}
			if (prc == LGP_OK)
				public_ok = 1;
			else if (dopublic) {
				ui_err("no public payload found in %s (not hidden with --public; "
				    "if it was hidden with -e, add -e)\n",
				    argc > 0 ? argv[0] : "(stdin)");
				exit(1);
			}
		}

		if (!public_ok) {
			if (larp_retrieve(&bitmap, cfg1.flags, key, &data,
			    &datalen) == 0) {
				larp_ok = 1;
				ui_print(stderr, "{cyn}Payload:{/} {yel}larponly{/}\n");
			} else if (dolarp) {
				ui_err("no --larponly payload found (wrong passphrase, "
				    "altered image, or add -e if it was used)\n");
				exit(1);
			}
		}

		if (!public_ok && !larp_ok) {
			/* Initialize random data stream */
			arc4_initkey(&as,  "Encryption", key, strlen(key));
			tas = as;

			iterator_init(&iter, &bitmap, key, strlen(key));

			encdata = steg_retrieve(&datalen, &bitmap, &iter, &as,
						cfg1.flags);

			data = decode_data(encdata, &datalen, &tas, cfg1.flags);
			free(encdata);
			if (datalen < 0) {
				ui_err("error-correcting decode failed (wrong passphrase, "
				    "or not hidden with -e)\n");
				exit(1);
			}
		}

		check_trailer(data, &datalen, verify_path, public_ok);
		if (outpath != NULL)
			fout = open_output(outpath);
		fwrite(data, datalen, sizeof(u_char), fout);
		if (!scan_child)
			finish_output(fout);
		free(data);

		if (scan_child) {
			FILE *rep = lg_fdopen(scan_saved_fd, "w");

			if (rep == NULL)
				exit(1);
			fflush(fout);
			rewind(fout);
			{
				int c0, text = 1, maybe;
				long cnt = 0, ok = 0;

				while (cnt < 60 && (c0 = fgetc(fout)) != EOF) {
					cnt++;
					if (c0 == '\n' || c0 == '\r' || c0 == '\t' ||
					    (c0 >= 32 && c0 <= 126))
						ok++;
				}
				text = cnt > 0 && ok * 10 >= cnt * 9;
				maybe = !text;
				if (maybe)
					ui_print(rep, "{yel}{b}MAYBE{/} %s {dim}(%d bytes%s){/}\n",
					    argv[0], datalen,
					    doerror ? ", error-correcting" : "");
				else
					ui_print(rep, "{grn}{b}FOUND{/} %s {dim}(%d bytes%s){/}\n",
					    argv[0], datalen,
					    doerror ? ", error-correcting" : "");
			}
			print_preview(rep, fout, datalen);
			fflush(rep);
			exit(0);
		}
	}

	free(bitmap.bitmap);
	free(bitmap.locked);

	free_pnm(image);

	if (dowipe && !doretrieve && data != NULL && outpath != NULL)
		cleanup_path = NULL;	/* never delete the hidden copy from here on */
	if (dowipe && !doretrieve && data != NULL && outpath != NULL)
		wipe_cover(lg_self_path(progname), wipe_msg, argv[0],
		    outpath, wipe_key, dopublic, dolarp);
	cleanup_path = NULL;	/* success: keep the output file */
	lgo_wipe(&lk);
	return 0;
}



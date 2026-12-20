/*
 * png.c - PNG carrier handler for larpguess
 *
 * PNG is lossless, so the pixel bytes can be handled exactly like PNM data:
 * the least significant bit of every colour sample carries the message. The
 * codec is self-contained (inflate, filtering, Adam7 and a small deflate
 * encoder) so that the program needs neither libpng nor zlib, which keeps the
 * native Windows build free of dependencies.
 *
 * Reading accepts every non-16-bit PNG: grayscale, RGB, palette, with or
 * without alpha, 1/2/4/8 bits, interlaced or not. Samples are expanded to 8
 * bits and palette images become RGB. The alpha channel (also tRNS) is kept
 * aside, never modified, and written back, so transparency is untouched.
 * Colour space chunks (gAMA, cHRM, sRGB, iCCP, pHYs) are carried over; other
 * ancillary chunks (text, time, thumbnails, animation) are dropped. The output
 * is always a plain 8-bit, non-interlaced PNG.
 *
 * This file is under the same license as the rest of the project.
 */
#include <sys/types.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <setjmp.h>

#include "config.h"
#include "compat.h"
#include "larpguess.h"
#include "pnm.h"
#include "png.h"

/* The functions that can be used to handle a PNG data object */

handler png_handler = {
	"png",
	NULL,
	init_pnm,
	read_png,
	write_png,
	bitmap_from_pnm,
	bitmap_to_pnm,
	preserve_pnm,
};

/* chunk type for messages: never echo bytes from an untrusted file as is */
static const char *
safe_type(const u_char *t)
{
	static char buf[5];
	int i;

	for (i = 0; i < 4; i++)
		buf[i] = ((t[i] | 0x20) >= 'a' && (t[i] | 0x20) <= 'z') ? t[i] : '?';
	buf[4] = '\0';
	return buf;
}

static void
png_fail(const char *msg)
{
	fprintf(stderr, "PNG: %s\n", msg);
	exit(1);
}

/* ------------------------------------------------------------------ */
/* Checksums                                                            */
/* ------------------------------------------------------------------ */

static u_int32_t crc_table[256];
static int crc_ready;

static u_int32_t
crc32_update(u_int32_t crc, const u_char *p, size_t n)
{
	if (!crc_ready) {
		u_int32_t c, k;
		int i;

		for (i = 0; i < 256; i++) {
			c = (u_int32_t)i;
			for (k = 0; k < 8; k++)
				c = (c & 1) ? 0xedb88320u ^ (c >> 1) : c >> 1;
			crc_table[i] = c;
		}
		crc_ready = 1;
	}
	crc = ~crc;
	while (n--)
		crc = crc_table[(crc ^ *p++) & 0xff] ^ (crc >> 8);
	return ~crc;
}

static u_int32_t
adler32(const u_char *p, size_t n)
{
	u_int32_t a = 1, b = 0;

	while (n > 0) {
		size_t k = n < 5552 ? n : 5552;

		n -= k;
		while (k--) {
			a += *p++;
			b += a;
		}
		a %= 65521;
		b %= 65521;
	}
	return (b << 16) | a;
}

static u_int32_t
get32(const u_char *p)
{
	return ((u_int32_t)p[0] << 24) | ((u_int32_t)p[1] << 16) |
	    ((u_int32_t)p[2] << 8) | p[3];
}

static void
put32(u_char *p, u_int32_t v)
{
	p[0] = v >> 24;
	p[1] = v >> 16;
	p[2] = v >> 8;
	p[3] = v;
}

/* ------------------------------------------------------------------ */
/* Inflate (RFC 1951), canonical Huffman decoding as in zlib's puff.c   */
/* ------------------------------------------------------------------ */

#define MAXBITS		15
#define MAXLCODES	286
#define MAXDCODES	30
#define FIXLCODES	288

struct istate {
	const u_char *in;
	size_t inlen, incnt;
	long bitbuf;
	int bitcnt;
	u_char *out;
	size_t outlen, outcnt;
	jmp_buf jb;
};

struct huff {
	short *count;		/* number of symbols of each length */
	short *symbol;		/* symbols ordered by code */
};

static void
inf_fail(struct istate *s)
{
	longjmp(s->jb, 1);
}

static int
getbits(struct istate *s, int need)
{
	long val = s->bitbuf;

	while (s->bitcnt < need) {
		if (s->incnt == s->inlen)
			inf_fail(s);
		val |= (long)s->in[s->incnt++] << s->bitcnt;
		s->bitcnt += 8;
	}
	s->bitbuf = val >> need;
	s->bitcnt -= need;
	return (int)(val & ((1L << need) - 1));
}

static int
decode(struct istate *s, const struct huff *h)
{
	int len, code = 0, first = 0, count, index = 0;

	for (len = 1; len <= MAXBITS; len++) {
		code |= getbits(s, 1);
		count = h->count[len];
		if (code - count < first)
			return h->symbol[index + (code - first)];
		index += count;
		first += count;
		first <<= 1;
		code <<= 1;
	}
	inf_fail(s);
	return -1;
}

/* Returns 0 for a complete code, >0 for an incomplete one, <0 if oversubscribed. */
static int
construct(struct huff *h, const short *length, int n)
{
	int symbol, len, left;
	short offs[MAXBITS + 1];

	for (len = 0; len <= MAXBITS; len++)
		h->count[len] = 0;
	for (symbol = 0; symbol < n; symbol++)
		h->count[length[symbol]]++;
	if (h->count[0] == n)
		return 0;
	left = 1;
	for (len = 1; len <= MAXBITS; len++) {
		left <<= 1;
		left -= h->count[len];
		if (left < 0)
			return left;
	}
	offs[1] = 0;
	for (len = 1; len < MAXBITS; len++)
		offs[len + 1] = offs[len] + h->count[len];
	for (symbol = 0; symbol < n; symbol++)
		if (length[symbol] != 0)
			h->symbol[offs[length[symbol]]++] = (short)symbol;
	return left;
}

static const short lbase[29] = {
	3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
	35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
static const short lext[29] = {
	0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
	3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
static const short dbase[30] = {
	1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
	257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145,
	8193, 12289, 16385, 24577 };
static const short dext[30] = {
	0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
	7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };

static void
codes(struct istate *s, const struct huff *lencode, const struct huff *distcode)
{
	int symbol, len;
	unsigned dist;

	do {
		symbol = decode(s, lencode);
		if (symbol < 256) {
			if (s->outcnt == s->outlen)
				inf_fail(s);
			s->out[s->outcnt++] = (u_char)symbol;
		} else if (symbol > 256) {
			symbol -= 257;
			if (symbol >= 29)
				inf_fail(s);
			len = lbase[symbol] + getbits(s, lext[symbol]);
			symbol = decode(s, distcode);
			if (symbol >= MAXDCODES)
				inf_fail(s);
			dist = dbase[symbol] + getbits(s, dext[symbol]);
			if (dist > s->outcnt || s->outcnt + len > s->outlen)
				inf_fail(s);
			while (len--) {
				s->out[s->outcnt] = s->out[s->outcnt - dist];
				s->outcnt++;
			}
		}
	} while (symbol != 256);
}

static void
inf_stored(struct istate *s)
{
	unsigned len;

	s->bitbuf = 0;
	s->bitcnt = 0;
	if (s->incnt + 4 > s->inlen)
		inf_fail(s);
	len = s->in[s->incnt] | (s->in[s->incnt + 1] << 8);
	if (len != (~(s->in[s->incnt + 2] | (s->in[s->incnt + 3] << 8)) & 0xffff))
		inf_fail(s);
	s->incnt += 4;
	if (s->incnt + len > s->inlen || s->outcnt + len > s->outlen)
		inf_fail(s);
	memcpy(s->out + s->outcnt, s->in + s->incnt, len);
	s->incnt += len;
	s->outcnt += len;
}

static void
inf_fixed(struct istate *s)
{
	static int ready;
	static short lencnt[MAXBITS + 1], lensym[FIXLCODES];
	static short distcnt[MAXBITS + 1], distsym[MAXDCODES];
	static struct huff lencode = { lencnt, lensym };
	static struct huff distcode = { distcnt, distsym };

	if (!ready) {
		int symbol;
		short lengths[FIXLCODES];

		for (symbol = 0; symbol < 144; symbol++)
			lengths[symbol] = 8;
		for (; symbol < 256; symbol++)
			lengths[symbol] = 9;
		for (; symbol < 280; symbol++)
			lengths[symbol] = 7;
		for (; symbol < FIXLCODES; symbol++)
			lengths[symbol] = 8;
		construct(&lencode, lengths, FIXLCODES);
		for (symbol = 0; symbol < MAXDCODES; symbol++)
			lengths[symbol] = 5;
		construct(&distcode, lengths, MAXDCODES);
		ready = 1;
	}
	codes(s, &lencode, &distcode);
}

static void
inf_dynamic(struct istate *s)
{
	static const short order[19] = {
	    16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
	int nlen, ndist, ncode, index, err;
	short lengths[MAXLCODES + MAXDCODES];
	short lencnt[MAXBITS + 1], lensym[MAXLCODES];
	short distcnt[MAXBITS + 1], distsym[MAXDCODES];
	struct huff lencode = { lencnt, lensym };
	struct huff distcode = { distcnt, distsym };

	nlen = getbits(s, 5) + 257;
	ndist = getbits(s, 5) + 1;
	ncode = getbits(s, 4) + 4;
	if (nlen > MAXLCODES || ndist > MAXDCODES)
		inf_fail(s);

	for (index = 0; index < ncode; index++)
		lengths[order[index]] = (short)getbits(s, 3);
	for (; index < 19; index++)
		lengths[order[index]] = 0;
	err = construct(&lencode, lengths, 19);
	if (err != 0)
		inf_fail(s);

	index = 0;
	while (index < nlen + ndist) {
		int symbol, len;

		symbol = decode(s, &lencode);
		if (symbol < 16)
			lengths[index++] = (short)symbol;
		else {
			len = 0;
			if (symbol == 16) {
				if (index == 0)
					inf_fail(s);
				len = lengths[index - 1];
				symbol = 3 + getbits(s, 2);
			} else if (symbol == 17)
				symbol = 3 + getbits(s, 3);
			else
				symbol = 11 + getbits(s, 7);
			if (index + symbol > nlen + ndist)
				inf_fail(s);
			while (symbol--)
				lengths[index++] = (short)len;
		}
	}
	if (lengths[256] == 0)
		inf_fail(s);

	err = construct(&lencode, lengths, nlen);
	if (err < 0 || (err > 0 && nlen - lencode.count[0] != 1))
		inf_fail(s);
	err = construct(&distcode, lengths + nlen, ndist);
	if (err < 0 || (err > 0 && ndist - distcode.count[0] != 1))
		inf_fail(s);
	codes(s, &lencode, &distcode);
}

static int
inflate_blocks(struct istate *s)
{
	volatile int last = 0;

	if (setjmp(s->jb))
		return -1;
	do {
		last = getbits(s, 1);
		switch (getbits(s, 2)) {
		case 0:
			inf_stored(s);
			break;
		case 1:
			inf_fixed(s);
			break;
		case 2:
			inf_dynamic(s);
			break;
		default:
			return -1;
		}
	} while (!last);
	return 0;
}

/*
 * Decompress a zlib stream into exactly outlen bytes. Returns 0 on success.
 */
static int
zlib_inflate(const u_char *in, size_t inlen, u_char *out, size_t outlen)
{
	struct istate s;

	if (inlen < 6 || (in[0] & 0x0f) != 8 || (in[0] >> 4) > 7 ||
	    ((in[0] << 8) | in[1]) % 31 != 0 || (in[1] & 0x20))
		return -1;

	s.in = in + 2;
	s.inlen = inlen - 2;
	s.incnt = 0;
	s.bitbuf = 0;
	s.bitcnt = 0;
	s.out = out;
	s.outlen = outlen;
	s.outcnt = 0;

	if (inflate_blocks(&s) != 0 || s.outcnt != outlen)
		return -1;
	if (s.incnt + 4 > s.inlen ||
	    get32(s.in + s.incnt) != adler32(out, outlen))
		return -1;
	return 0;
}

/* ------------------------------------------------------------------ */
/* Deflate (RFC 1951): LZ77 with hash chains and the fixed Huffman code */
/* ------------------------------------------------------------------ */

struct obuf {
	u_char *p;
	size_t len, cap;
};

static void
ob_put(struct obuf *o, const void *data, size_t n)
{
	if (o->len + n > o->cap) {
		size_t cap = o->cap ? o->cap : 65536;

		while (cap < o->len + n)
			cap *= 2;
		o->p = realloc(o->p, cap);
		if (o->p == NULL)
			png_fail("out of memory");
		o->cap = cap;
	}
	memcpy(o->p + o->len, data, n);
	o->len += n;
}

struct bitw {
	struct obuf *o;
	u_int32_t acc;
	int n;
};

static void
bw_put(struct bitw *w, u_int32_t v, int nbits)
{
	w->acc |= v << w->n;
	w->n += nbits;
	while (w->n >= 8) {
		u_char b = (u_char)w->acc;

		ob_put(w->o, &b, 1);
		w->acc >>= 8;
		w->n -= 8;
	}
}

static u_int32_t
revbits(u_int32_t v, int n)
{
	u_int32_t r = 0;

	while (n--) {
		r = (r << 1) | (v & 1);
		v >>= 1;
	}
	return r;
}

static void
put_lit(struct bitw *w, int sym)	/* fixed code for literal/length symbols */
{
	if (sym < 144)
		bw_put(w, revbits(0x30 + sym, 8), 8);
	else if (sym < 256)
		bw_put(w, revbits(0x190 + sym - 144, 9), 9);
	else if (sym < 280)
		bw_put(w, revbits(sym - 256, 7), 7);
	else
		bw_put(w, revbits(0xc0 + sym - 280, 8), 8);
}

static void
put_match(struct bitw *w, int len, int dist)
{
	int i;

	for (i = 28; lbase[i] > len; i--)
		;
	put_lit(w, 257 + i);
	if (lext[i])
		bw_put(w, (u_int32_t)(len - lbase[i]), lext[i]);
	for (i = 29; dbase[i] > dist; i--)
		;
	bw_put(w, revbits((u_int32_t)i, 5), 5);
	if (dext[i])
		bw_put(w, (u_int32_t)(dist - dbase[i]), dext[i]);
}

#define WSIZE		32768
#define HASH_BITS	15
#define MAX_CHAIN	48
#define MIN_MATCH	3
#define MAX_MATCH	258

static u_int32_t
hash3(const u_char *p)
{
	return (((u_int32_t)p[0] << 10) ^ ((u_int32_t)p[1] << 5) ^ p[2]) &
	    ((1u << HASH_BITS) - 1);
}

/* One fixed-Huffman deflate block holding all of in[0..n). */
static void
deflate_fixed(struct obuf *o, const u_char *in, size_t n)
{
	struct bitw w = { o, 0, 0 };
	long *head, *prev;
	size_t pos = 0, i;

	head = malloc(sizeof(long) << HASH_BITS);
	prev = malloc(sizeof(long) * WSIZE);
	if (head == NULL || prev == NULL)
		png_fail("out of memory");
	for (i = 0; i < (1u << HASH_BITS); i++)
		head[i] = -1;

	bw_put(&w, 1, 1);	/* final block */
	bw_put(&w, 1, 2);	/* fixed Huffman codes */

	while (pos < n) {
		int best = 0, bdist = 0;

		if (pos + MIN_MATCH <= n) {
			u_int32_t h = hash3(in + pos);
			long cand = head[h];
			int chain = MAX_CHAIN;
			size_t maxlen = n - pos < MAX_MATCH ? n - pos : MAX_MATCH;

			while (cand >= 0 && pos - (size_t)cand <= WSIZE &&
			    chain--) {
				size_t l = 0;

				if (in[cand + best] == in[pos + best] || best == 0) {
					while (l < maxlen && in[cand + l] == in[pos + l])
						l++;
					if ((int)l > best) {
						best = (int)l;
						bdist = (int)(pos - (size_t)cand);
						if (l == maxlen)
							break;
					}
				}
				cand = prev[cand & (WSIZE - 1)];
			}
		}
		if (best >= MIN_MATCH) {
			put_match(&w, best, bdist);
			for (i = 0; i < (size_t)best; i++, pos++)
				if (pos + MIN_MATCH <= n) {
					u_int32_t h = hash3(in + pos);

					prev[pos & (WSIZE - 1)] = head[h];
					head[h] = (long)pos;
				}
		} else {
			put_lit(&w, in[pos]);
			if (pos + MIN_MATCH <= n) {
				u_int32_t h = hash3(in + pos);

				prev[pos & (WSIZE - 1)] = head[h];
				head[h] = (long)pos;
			}
			pos++;
		}
	}
	put_lit(&w, 256);	/* end of block */
	if (w.n > 0)
		bw_put(&w, 0, 8 - w.n);

	free(head);
	free(prev);
}

/* ------------------------------------------------------------------ */
/* PNG reading                                                          */
/* ------------------------------------------------------------------ */

static u_char *
slurp(FILE *f, size_t *len)
{
	u_char *buf = NULL;
	size_t cap = 0, n = 0, r;

	for (;;) {
		if (n == cap) {
			cap = cap ? cap * 2 : 1 << 16;
			buf = realloc(buf, cap);
			if (buf == NULL)
				png_fail("out of memory");
		}
		r = fread(buf + n, 1, cap - n, f);
		n += r;
		if (r == 0)
			break;
	}
	if (ferror(f)) {
		perror("Error occurred while reading input file");
		exit(1);
	}
	*len = n;
	return buf;
}

struct pnginfo {
	u_int32_t w, h;
	int depth, ctype, interlace;
	int channels;		/* samples per pixel in the file */
	u_char pal[256][3];
	u_char trns[256];
	int npal, ntrns;
	int key_ok;		/* tRNS colour key (gray / RGB) present */
	int key[3];
};

static const struct { int x0, y0, dx, dy; } adam7[7] = {
	{ 0, 0, 8, 8 }, { 4, 0, 8, 8 }, { 0, 4, 4, 8 }, { 2, 0, 4, 4 },
	{ 0, 2, 2, 4 }, { 1, 0, 2, 2 }, { 0, 1, 1, 2 }
};

static int
paeth(int a, int b, int c)
{
	int p = a + b - c;
	int pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);

	if (pa <= pb && pa <= pc)
		return a;
	return pb <= pc ? b : c;
}

static void
unfilter_row(int ft, u_char *row, const u_char *up, size_t n, int bpp)
{
	size_t i;

	switch (ft) {
	case 0:
		break;
	case 1:
		for (i = bpp; i < n; i++)
			row[i] = (u_char)(row[i] + row[i - bpp]);
		break;
	case 2:
		for (i = 0; i < n; i++)
			row[i] = (u_char)(row[i] + up[i]);
		break;
	case 3:
		for (i = 0; i < n; i++) {
			int a = i >= (size_t)bpp ? row[i - bpp] : 0;

			row[i] = (u_char)(row[i] + ((a + up[i]) >> 1));
		}
		break;
	case 4:
		for (i = 0; i < n; i++) {
			int a = i >= (size_t)bpp ? row[i - bpp] : 0;
			int c = i >= (size_t)bpp ? up[i - bpp] : 0;

			row[i] = (u_char)(row[i] + paeth(a, up[i], c));
		}
		break;
	default:
		png_fail("bad filter type");
	}
}

/* sample number k of a row with bit depth d (1, 2, 4 or 8) */
static int
sample(const u_char *row, size_t k, int d)
{
	if (d == 8)
		return row[k];
	{
		size_t bit = k * d;
		int shift = 8 - d - (int)(bit & 7);

		return (row[bit >> 3] >> shift) & ((1 << d) - 1);
	}
}

/*
 * Store one decoded pixel. `px` points at the pixel's samples in unpacked
 * form (one int per sample).
 */
static void
store_pixel(image *im, const struct pnginfo *pi, size_t pos, const int *v)
{
	u_char *o = im->img + pos * im->depth;
	int scale = pi->depth < 8 ? 255 / ((1 << pi->depth) - 1) : 1;
	int a = 255;

	switch (pi->ctype) {
	case 0:
		o[0] = (u_char)(v[0] * scale);
		if (pi->key_ok && v[0] == pi->key[0])
			a = 0;
		break;
	case 2:
		o[0] = (u_char)v[0];
		o[1] = (u_char)v[1];
		o[2] = (u_char)v[2];
		if (pi->key_ok && v[0] == pi->key[0] && v[1] == pi->key[1] &&
		    v[2] == pi->key[2])
			a = 0;
		break;
	case 3:
		if (v[0] >= pi->npal)
			png_fail("palette index out of range");
		o[0] = pi->pal[v[0]][0];
		o[1] = pi->pal[v[0]][1];
		o[2] = pi->pal[v[0]][2];
		if (v[0] < pi->ntrns)
			a = pi->trns[v[0]];
		break;
	case 4:
		o[0] = (u_char)v[0];
		a = v[1];
		break;
	case 6:
		o[0] = (u_char)v[0];
		o[1] = (u_char)v[1];
		o[2] = (u_char)v[2];
		a = v[3];
		break;
	}
	if (im->alpha)
		im->alpha[pos] = (u_char)a;
}

image *
read_png(FILE *fin)
{
	image *im;
	struct pnginfo pi;
	u_char *file, *idat = NULL, *raw;
	size_t flen, pos, idatlen = 0, idatcap = 0, rawlen;
	int seen_ihdr = 0, seen_iend = 0, seen_plte = 0, pass, npass;
	struct obuf meta = { NULL, 0, 0 };
	u_int64_t total;
	int bitsperpix;

	file = slurp(fin, &flen);
	if (flen < 8 || memcmp(file, PNG_SIGNATURE, 8) != 0)
		png_fail("not a PNG file");

	memset(&pi, 0, sizeof(pi));
	for (pos = 8; pos + 12 <= flen && !seen_iend; ) {
		u_int32_t len = get32(file + pos);
		const u_char *type = file + pos + 4, *d = file + pos + 8;

		if (len > 0x7fffffffu || pos + 12 + (size_t)len > flen)
			png_fail("truncated or damaged file");
		if (get32(d + len) != crc32_update(0, type, (size_t)len + 4)) {
			fprintf(stderr, "PNG: bad checksum in chunk '%s'\n",
			    safe_type(type));
			exit(1);
		}

		if (!memcmp(type, "IHDR", 4)) {
			if (seen_ihdr || len != 13)
				png_fail("bad IHDR chunk");
			seen_ihdr = 1;
			pi.w = get32(d);
			pi.h = get32(d + 4);
			pi.depth = d[8];
			pi.ctype = d[9];
			pi.interlace = d[12];
			if (d[10] != 0 || d[11] != 0 || pi.interlace > 1)
				png_fail("unsupported compression, filter or "
				    "interlace method");
			switch (pi.ctype) {
			case 0: pi.channels = 1; break;
			case 2: pi.channels = 3; break;
			case 3: pi.channels = 1; break;
			case 4: pi.channels = 2; break;
			case 6: pi.channels = 4; break;
			default: png_fail("bad colour type");
			}
			if (pi.depth == 16)
				png_fail("16-bit PNG is not supported; convert it to "
				    "8 bits per channel first");
			if (!(pi.depth == 1 || pi.depth == 2 || pi.depth == 4 ||
			    pi.depth == 8) ||
			    (pi.ctype == 3 && pi.depth > 8) ||
			    ((pi.ctype == 2 || pi.ctype == 4 || pi.ctype == 6) &&
			    pi.depth != 8))
				png_fail("bad bit depth for this colour type");
		} else if (!seen_ihdr) {
			png_fail("IHDR chunk missing");
		} else if (!memcmp(type, "PLTE", 4)) {
			u_int32_t i;

			if (len % 3 || len == 0 || len > 768)
				png_fail("bad PLTE chunk");
			pi.npal = len / 3;
			for (i = 0; i < len; i++)
				pi.pal[i / 3][i % 3] = d[i];
			seen_plte = 1;
		} else if (!memcmp(type, "tRNS", 4)) {
			if (pi.ctype == 3) {
				if (len > 256)
					png_fail("bad tRNS chunk");
				memset(pi.trns, 255, sizeof(pi.trns));
				memcpy(pi.trns, d, len);
				pi.ntrns = (int)len;
			} else if (pi.ctype == 0 && len == 2) {
				pi.key_ok = 1;
				pi.key[0] = (d[0] << 8) | d[1];
			} else if (pi.ctype == 2 && len == 6) {
				pi.key_ok = 1;
				pi.key[0] = (d[0] << 8) | d[1];
				pi.key[1] = (d[2] << 8) | d[3];
				pi.key[2] = (d[4] << 8) | d[5];
			}
		} else if (!memcmp(type, "IDAT", 4)) {
			if (idatlen + len > idatcap) {
				idatcap = (idatlen + len) * 2;
				idat = realloc(idat, idatcap);
				if (idat == NULL)
					png_fail("out of memory");
			}
			memcpy(idat + idatlen, d, len);
			idatlen += len;
		} else if (!memcmp(type, "IEND", 4)) {
			seen_iend = 1;
		} else if (!memcmp(type, "acTL", 4)) {
			fprintf(stderr, "PNG: animated image, only the first "
			    "frame is used\n");
		} else if (!idatlen && (!memcmp(type, "gAMA", 4) ||
		    !memcmp(type, "cHRM", 4) || !memcmp(type, "sRGB", 4) ||
		    !memcmp(type, "iCCP", 4) || !memcmp(type, "pHYs", 4))) {
			/* colour space and density: keep verbatim */
			ob_put(&meta, file + pos, (size_t)len + 12);
		} else if (!(type[0] & 0x20)) {
			fprintf(stderr, "PNG: unknown critical chunk '%s'\n",
			    safe_type(type));
			exit(1);
		}
		pos += (size_t)len + 12;
	}
	if (!seen_ihdr || idatlen == 0)
		png_fail("no image data");
	if (pi.ctype == 3 && !seen_plte)
		png_fail("palette missing");
	if (pi.w <= 1 || pi.h <= 1)
		png_fail("unsupported value range (image too small)");

	im = checkedmalloc(sizeof(*im));
	memset(im, 0, sizeof(*im));
	im->x = (int)pi.w;
	im->y = (int)pi.h;
	im->max = 255;
	im->depth = (pi.ctype == 0 || pi.ctype == 4) ? 1 : 3;
	if (pi.w > 0x7fffffffu || pi.h > 0x7fffffffu)
		png_fail("image too large");
	total = (u_int64_t)pi.w * pi.h * im->depth;
	bitsperpix = pi.channels * pi.depth;
	if (total > (u_int64_t)INT_MAX ||
	    (u_int64_t)pi.w * pi.h * ((bitsperpix + 7) / 8 + 1) > (u_int64_t)INT_MAX)
		png_fail("image too large");

	/* size of the decompressed data, filter bytes included */
	npass = pi.interlace ? 7 : 1;
	rawlen = 0;
	for (pass = 0; pass < npass; pass++) {
		u_int32_t pw, ph;

		if (pi.interlace) {
			pw = (pi.w - adam7[pass].x0 + adam7[pass].dx - 1) /
			    adam7[pass].dx;
			ph = (pi.h - adam7[pass].y0 + adam7[pass].dy - 1) /
			    adam7[pass].dy;
			if (pi.w <= (u_int32_t)adam7[pass].x0 ||
			    pi.h <= (u_int32_t)adam7[pass].y0)
				pw = ph = 0;
		} else {
			pw = pi.w;
			ph = pi.h;
		}
		if (pw && ph)
			rawlen += (size_t)ph * (1 + ((size_t)pw * bitsperpix + 7) / 8);
	}
	raw = checkedmalloc(rawlen);
	if (zlib_inflate(idat, idatlen, raw, rawlen) != 0)
		png_fail("damaged image data");
	free(idat);

	im->img = checkedmalloc((size_t)total);
	if (pi.ctype == 4 || pi.ctype == 6 ||
	    (pi.ctype == 3 && pi.ntrns) || pi.key_ok) {
		im->alpha = checkedmalloc((size_t)pi.w * pi.h);
		/* tRNS colour keys apply only to the matching 8/low-bit values */
	}
	if (pi.ctype == 3)
		fprintf(stderr, "PNG: palette image, converted to RGB\n");
	else if (pi.depth < 8)
		fprintf(stderr, "PNG: %d-bit image, expanded to 8 bits\n",
		    pi.depth);

	/* unfilter and place the pixels, pass by pass */
	{
		size_t off = 0;
		int bpp = (bitsperpix + 7) / 8;

		for (pass = 0; pass < npass; pass++) {
			u_int32_t pw, ph, y, x;
			size_t rowbytes;
			u_char *prev, *zrow;
			int x0 = 0, y0 = 0, dx = 1, dy = 1;

			if (pi.interlace) {
				x0 = adam7[pass].x0;
				y0 = adam7[pass].y0;
				dx = adam7[pass].dx;
				dy = adam7[pass].dy;
				if (pi.w <= (u_int32_t)x0 || pi.h <= (u_int32_t)y0)
					continue;
				pw = (pi.w - x0 + dx - 1) / dx;
				ph = (pi.h - y0 + dy - 1) / dy;
			} else {
				pw = pi.w;
				ph = pi.h;
			}
			rowbytes = ((size_t)pw * bitsperpix + 7) / 8;
			zrow = calloc(rowbytes + 1, 1);
			if (zrow == NULL)
				png_fail("out of memory");
			prev = zrow;
			for (y = 0; y < ph; y++) {
				u_char *row = raw + off + 1;

				unfilter_row(raw[off], row, prev, rowbytes, bpp);
				for (x = 0; x < pw; x++) {
					int v[4], k;
					size_t at = (size_t)(y0 + y * dy) * pi.w +
					    (x0 + x * dx);

					for (k = 0; k < pi.channels; k++)
						v[k] = sample(row, (size_t)x * pi.channels + k,
						    pi.depth);
					store_pixel(im, &pi, at, v);
				}
				prev = row;
				off += 1 + rowbytes;
			}
			free(zrow);
		}
	}
	free(raw);
	free(file);

	if (meta.len) {
		im->meta = meta.p;
		im->metalen = meta.len;
	}
	return im;
}

/* ------------------------------------------------------------------ */
/* PNG writing                                                          */
/* ------------------------------------------------------------------ */

static void
put_chunk(FILE *f, const char *type, const u_char *data, size_t len)
{
	u_char hdr[8], tail[4];
	u_int32_t crc;

	put32(hdr, (u_int32_t)len);
	memcpy(hdr + 4, type, 4);
	crc = crc32_update(0, hdr + 4, 4);
	if (len)
		crc = crc32_update(crc, data, len);
	put32(tail, crc);
	fwrite(hdr, 1, 8, f);
	if (len)
		fwrite(data, 1, len, f);
	fwrite(tail, 1, 4, f);
}

static size_t
row_cost(const u_char *r, size_t n)
{
	size_t i, sum = 0;

	for (i = 0; i < n; i++)
		sum += (size_t)abs((signed char)r[i]);
	return sum;
}

void
write_png(FILE *fout, image *im)
{
	size_t w = (size_t)im->x, h = (size_t)im->y;
	int color = im->depth, chans, ctype;
	size_t rowbytes, x, y, off;
	u_char *raw, *rows[2], *filt[5];
	struct obuf z = { NULL, 0, 0 };
	u_char ihdr[13], zhdr[2] = { 0x78, 0x9c }, tail[4];
	size_t pos;
	int i;

	if (color != 1 && color != 3)
		png_fail("cannot write this kind of image as PNG");
	chans = color + (im->alpha ? 1 : 0);
	ctype = color == 1 ? (im->alpha ? 4 : 0) : (im->alpha ? 6 : 2);
	rowbytes = w * chans;

	raw = checkedmalloc((rowbytes + 1) * h);
	rows[0] = checkedmalloc(rowbytes);	/* current row, unfiltered */
	rows[1] = calloc(rowbytes, 1);		/* previous row, unfiltered */
	if (rows[1] == NULL)
		png_fail("out of memory");
	for (i = 1; i < 5; i++)
		filt[i] = checkedmalloc(rowbytes);

	for (y = 0; y < h; y++) {
		const u_char *c = im->img + y * w * color;
		const u_char *a = im->alpha ? im->alpha + y * w : NULL;
		u_char *cur = rows[0], *up = rows[1];
		const u_char *bestrow = cur;
		size_t cost, bestcost = (size_t)-1;
		int ft, best = 0;

		/* interleave colour and alpha into one row */
		for (x = 0; x < w; x++) {
			int k;

			for (k = 0; k < color; k++)
				cur[x * chans + k] = c[x * color + k];
			if (a)
				cur[x * chans + color] = a[x];
		}
		/* try every filter and keep the one with the smallest sum of
		 * absolute values, the usual heuristic */
		for (ft = 0; ft < 5; ft++) {
			const u_char *res = cur;

			if (ft) {
				u_char *dst = filt[ft];

				for (x = 0; x < rowbytes; x++) {
					int A = x >= (size_t)chans ? cur[x - chans] : 0;
					int B = up[x];
					int C = x >= (size_t)chans ? up[x - chans] : 0;
					int pred = 0;

					switch (ft) {
					case 1: pred = A; break;
					case 2: pred = B; break;
					case 3: pred = (A + B) >> 1; break;
					case 4: pred = paeth(A, B, C); break;
					}
					dst[x] = (u_char)(cur[x] - pred);
				}
				res = dst;
			}
			cost = row_cost(res, rowbytes);
			if (cost < bestcost) {
				bestcost = cost;
				best = ft;
				bestrow = res;
			}
		}
		off = y * (rowbytes + 1);
		raw[off] = (u_char)best;
		memcpy(raw + off + 1, bestrow, rowbytes);
		/* this row becomes the "up" row of the next one */
		rows[0] = up;
		rows[1] = cur;
	}

	/* zlib stream: header, one fixed-Huffman deflate block, Adler-32 */
	ob_put(&z, zhdr, 2);
	deflate_fixed(&z, raw, (rowbytes + 1) * h);
	put32(tail, adler32(raw, (rowbytes + 1) * h));
	ob_put(&z, tail, 4);

	fwrite(PNG_SIGNATURE, 1, 8, fout);
	put32(ihdr, (u_int32_t)w);
	put32(ihdr + 4, (u_int32_t)h);
	ihdr[8] = 8;
	ihdr[9] = (u_char)ctype;
	ihdr[10] = ihdr[11] = ihdr[12] = 0;
	put_chunk(fout, "IHDR", ihdr, 13);
	if (im->meta && im->metalen)
		fwrite(im->meta, 1, im->metalen, fout);
	for (pos = 0; pos < z.len; ) {
		size_t n = z.len - pos < (1u << 20) ? z.len - pos : (1u << 20);

		put_chunk(fout, "IDAT", z.p + pos, n);
		pos += n;
	}
	put_chunk(fout, "IEND", NULL, 0);
	if (ferror(fout)) {
		perror("Error occurred while writing output file");
		exit(1);
	}

	free(z.p);
	free(raw);
	free(rows[0]);
	free(rows[1]);
	for (i = 1; i < 5; i++)
		free(filt[i]);
}

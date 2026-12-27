/*
 * txt: the payload becomes invisible Unicode characters, 2 bits each, spread
 *      over the spaces and line breaks of the cover.
 * mp4/m4a/m4v/mov: a trailing "free" box, which players skip.
 * mp3: an APEv2 binary item at the end (before ID3v1), which players skip.
 */
#include <stdlib.h>
#include <string.h>

#include "blob.h"
#include "compat.h"

/* U+200B, U+2060, U+2062, U+2063: no U+200C/D, which emoji and scripts use */
static const unsigned char zw[4][3] = {
	{ 0xE2, 0x80, 0x8B }, { 0xE2, 0x81, 0xA0 },
	{ 0xE2, 0x81, 0xA2 }, { 0xE2, 0x81, 0xA3 }
};

int
blob_type(const char *path)
{
	const char *e = strrchr(path, '.');

	if (e == NULL)
		return BLOB_NONE;
	e++;
	if (!strcasecmp(e, "txt") || !strcasecmp(e, "md"))
		return BLOB_TXT;
	if (!strcasecmp(e, "mp3"))
		return BLOB_MP3;
	if (!strcasecmp(e, "mp4") || !strcasecmp(e, "m4a") ||
	    !strcasecmp(e, "m4v") || !strcasecmp(e, "mov"))
		return BLOB_MP4;
	return BLOB_NONE;
}

static void *
fail(const char **err, const char *why)
{
	*err = why;
	return NULL;
}

static int
zw_at(const unsigned char *d, size_t len, size_t i)
{
	int k;

	if (i + 3 > len || d[i] != 0xE2)
		return -1;
	for (k = 0; k < 4; k++)
		if (d[i + 1] == zw[k][1] && d[i + 2] == zw[k][2])
			return k;
	return -1;
}

static int
is_break(unsigned char c)
{
	return c == ' ' || c == '\n';
}

static unsigned long
be32(const unsigned char *p)
{
	return (unsigned long)p[0] << 24 | (unsigned long)p[1] << 16 |
	    (unsigned long)p[2] << 8 | p[3];
}

static unsigned long
le32(const unsigned char *p)
{
	return (unsigned long)p[3] << 24 | (unsigned long)p[2] << 16 |
	    (unsigned long)p[1] << 8 | p[0];
}

static void
put_le32(unsigned char *p, unsigned long v)
{
	int i;

	for (i = 0; i < 4; i++)
		p[i] = (v >> (8 * i)) & 0xff;
}

/*
 * Walk the top-level boxes. Returns 0 if they cover the file exactly; *last
 * is then the offset of the final box.
 */
static int
mp4_walk(const unsigned char *d, size_t len, size_t *last)
{
	size_t off = 0;

	while (len - off >= 8) {
		unsigned long long n = be32(d + off);

		if (n == 1) {	/* 64-bit size */
			if (len - off < 16)
				return -1;
			n = (unsigned long long)be32(d + off + 8) << 32 |
			    be32(d + off + 12);
			if (n < 16)
				return -1;
		} else if (n < 8)	/* includes 0, "runs to EOF" */
			return -1;
		if (n > len - off)
			return -1;
		*last = off;
		off += (size_t)n;
	}
	return off == len && len > 0 ? 0 : -1;
}

/* end of the audio and APE data: an ID3v1 tag has to stay last */
static size_t
mp3_end(const unsigned char *d, size_t len)
{
	if (len >= 128 && memcmp(d + len - 128, "TAG", 3) == 0)
		return len - 128;
	return len;
}

#define APE_KEY		"Priv"
#define APE_KEYLEN	5		/* with the NUL */
#define APE_ITEMHDR	(8 + APE_KEYLEN)

static void
ape_frame(unsigned char *p, unsigned long size, unsigned long flags)
{
	memset(p, 0, 32);
	memcpy(p, "APETAGEX", 8);
	put_le32(p + 8, 2000);
	put_le32(p + 12, size);		/* items + footer */
	put_le32(p + 16, 1);		/* item count */
	put_le32(p + 20, flags);
}

static unsigned char *
txt_hide(const unsigned char *c, size_t clen, const unsigned char *pay,
    size_t plen, size_t *outlen, const char **err)
{
	size_t i, o = 0, slots = 0, seen = 0, done = 0, total = plen * 4;
	unsigned char *out;

	for (i = 0; i < clen; i++) {
		if (c[i] == 0)
			return fail(err, "the cover is not a UTF-8 text file");
		if (zw_at(c, clen, i) >= 0)
			return fail(err, "the cover already contains invisible "
			    "characters (does it hold a message?)");
		if (is_break(c[i]))
			slots++;
	}
	out = malloc(clen + total * 3 + 1);
	if (out == NULL)
		return fail(err, "out of memory");
	for (i = 0; i < clen; i++) {
		out[o++] = c[i];
		if (!is_break(c[i]))
			continue;
		seen++;
		for (; done < (unsigned long long)total * seen / slots; done++) {
			memcpy(out + o, zw[pay[done / 4] >> (2 * (done % 4)) & 3], 3);
			o += 3;
		}
	}
	for (; done < total; done++) {	/* cover without a single space */
		memcpy(out + o, zw[pay[done / 4] >> (2 * (done % 4)) & 3], 3);
		o += 3;
	}
	*outlen = o;
	return out;
}

unsigned char *
blob_hide(int type, const unsigned char *c, size_t clen,
    const unsigned char *pay, size_t plen, size_t *outlen, const char **err)
{
	unsigned char *out, *p;
	size_t end, last;

	if (clen == 0)		/* an empty file maps to NULL */
		c = (const unsigned char *)"";
	if (plen == 0)		/* an empty file maps to NULL */
		pay = (const unsigned char *)"";
	if (type == BLOB_TXT)
		return txt_hide(c, clen, pay, plen, outlen, err);

	if (type == BLOB_MP4) {
		if (clen < 8 || memcmp(c + 4, "ftyp", 4) != 0 ||
		    mp4_walk(c, clen, &last) != 0)
			return fail(err, "not an MP4/M4A file, or its box "
			    "structure is damaged");
		out = malloc(clen + 8 + plen);
		if (out == NULL)
			return fail(err, "out of memory");
		memcpy(out, c, clen);
		p = out + clen;
		p[0] = ((plen + 8) >> 24) & 0xff;
		p[1] = ((plen + 8) >> 16) & 0xff;
		p[2] = ((plen + 8) >> 8) & 0xff;
		p[3] = (plen + 8) & 0xff;
		memcpy(p + 4, "free", 4);
		memcpy(p + 8, pay, plen);
		*outlen = clen + 8 + plen;
		return out;
	}

	/* MP3: an ID3v2 tag or an MPEG frame sync has to start the file */
	if (clen < 4 || (memcmp(c, "ID3", 3) != 0 &&
	    !(c[0] == 0xFF && (c[1] & 0xE0) == 0xE0)))
		return fail(err, "not an MP3 file");
	end = mp3_end(c, clen);
	if (end >= 32 && memcmp(c + end - 32, "APETAGEX", 8) == 0)
		return fail(err, "the MP3 already has an APE tag (does it hold "
		    "a message?)");
	*outlen = clen + 32 + APE_ITEMHDR + plen + 32;
	out = malloc(*outlen);
	if (out == NULL)
		return fail(err, "out of memory");
	memcpy(out, c, end);
	p = out + end;
	ape_frame(p, APE_ITEMHDR + plen + 32, 0xA0000000UL);	/* header */
	p += 32;
	put_le32(p, plen);
	put_le32(p + 4, 2);					/* binary */
	memcpy(p + 8, APE_KEY, APE_KEYLEN);
	memcpy(p + APE_ITEMHDR, pay, plen);
	p += APE_ITEMHDR + plen;
	ape_frame(p, APE_ITEMHDR + plen + 32, 0x80000000UL);	/* footer */
	memcpy(p + 32, c + end, clen - end);
	return out;
}

unsigned char *
blob_find(int type, const unsigned char *d, size_t len, size_t *plen,
    const char **err)
{
	const unsigned char *src = NULL;
	unsigned char *out;
	size_t i, n = 0, last, end;

	if (len == 0)		/* an empty file maps to NULL */
		d = (const unsigned char *)"";
	if (type == BLOB_TXT) {
		out = calloc(len / 12 + 1, 1);
		if (out == NULL)
			return fail(err, "out of memory");
		for (i = 0; i < len; i++) {
			int v = zw_at(d, len, i);

			if (v < 0)
				continue;
			out[n / 4] |= v << (2 * (n % 4));
			n++;
			i += 2;
		}
		if (n == 0 || n % 4 != 0) {
			free(out);
			return fail(err, n == 0 ? "no hidden text found" :
			    "the hidden text is incomplete");
		}
		*plen = n / 4;
		return out;
	}

	if (type == BLOB_MP4) {
		if (mp4_walk(d, len, &last) == 0 && be32(d + last) >= 8 &&
		    memcmp(d + last + 4, "free", 4) == 0) {
			src = d + last + 8;
			n = len - last - 8;
		}
	} else {
		end = mp3_end(d, len);
		if (end >= 64 + APE_ITEMHDR &&
		    memcmp(d + end - 32, "APETAGEX", 8) == 0) {
			size_t size = le32(d + end - 20);

			if (size >= 32 + APE_ITEMHDR && size <= end) {
				const unsigned char *it = d + end - size;

				n = size - 32 - APE_ITEMHDR;
				if (le32(it) == n &&
				    memcmp(it + 8, APE_KEY, APE_KEYLEN) == 0)
					src = it + APE_ITEMHDR;
			}
		}
	}
	if (src == NULL || n == 0)
		return fail(err, "no hidden data found (was the file re-encoded "
		    "or re-tagged?)");
	out = malloc(n);
	if (out == NULL)
		return fail(err, "out of memory");
	memcpy(out, src, n);
	*plen = n;
	return out;
}

/*
 * --clean: the cover without what LarpGuess put into it. Text loses the
 * invisible characters it uses, MP3 loses its APEv2 item and MP4 loses the
 * trailing free boxes it appends to. Anything that doesn't match exactly is
 * left alone, so a damaged structure is reported, never guessed at.
 */
unsigned char *
blob_clean(int type, const unsigned char *c, size_t clen, size_t *outlen,
    size_t *removed, const char **err)
{
	unsigned char *out;
	size_t i, o = 0, n = 0;

	if (clen == 0)		/* an empty file maps to NULL */
		c = (const unsigned char *)"";
	*removed = 0;
	out = malloc(clen + 1);
	if (out == NULL)
		return fail(err, "out of memory");

	if (type == BLOB_TXT) {
		/* never edit a binary (or UTF-16) file that is merely named .txt */
		if (memchr(c, '\0', clen) != NULL) {
			free(out);
			return fail(err, "not a UTF-8 text file; left untouched");
		}
		for (i = 0; i < clen; ) {
			if (zw_at(c, clen, i) >= 0) {
				i += 3;
				n++;
				continue;
			}
			out[o++] = c[i++];
		}
	} else if (type == BLOB_MP4) {
		size_t keep = clen, last;

		if (clen < 8 || memcmp(c + 4, "ftyp", 4) != 0 ||
		    mp4_walk(c, clen, &last) != 0) {
			free(out);
			return fail(err, "not an MP4/M4A file, or its box structure is damaged");
		}
		/* the free boxes at the end are where LarpGuess stores its data */
		while (keep >= 8 && mp4_walk(c, keep, &last) == 0 &&
		    be32(c + last) >= 8 && memcmp(c + last + 4, "free", 4) == 0) {
			keep = last;
			n++;
		}
		memcpy(out, c, keep);
		o = keep;
	} else {
		size_t end = mp3_end(c, clen), size, start;

		if (end >= 64 + APE_ITEMHDR && memcmp(c + end - 32, "APETAGEX", 8) == 0) {
			size = le32(c + end - 20);
			if (size >= 32 + APE_ITEMHDR && size <= end - 32) {
				const unsigned char *it = c + end - size;

				start = end - size - 32;
				if (le32(it) == size - 32 - APE_ITEMHDR &&
				    memcmp(it + 8, APE_KEY, APE_KEYLEN) == 0 &&
				    memcmp(c + start, "APETAGEX", 8) == 0) {
					memcpy(out, c, start);
					memcpy(out + start, c + end, clen - end);
					o = start + (clen - end);
					n = 1;
				}
			}
		}
		if (n == 0) {
			memcpy(out, c, clen);
			o = clen;
		}
	}
	*outlen = o;
	*removed = n;
	return out;
}

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "strong.h"

static void
wipe(void *p, size_t n)
{
	volatile unsigned char *v = p;

	while (n--)
		*v++ = 0;
}

static uint32_t
le32(const unsigned char *p)
{
	return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 |
	    (uint32_t)p[3] << 24;
}

static uint64_t
le64(const unsigned char *p)
{
	return le32(p) | (uint64_t)le32(p + 4) << 32;
}

static void
put32(unsigned char *p, uint32_t v)
{
	int i;

	for (i = 0; i < 4; i++)
		p[i] = (unsigned char)(v >> (8 * i));
}

static void
put64(unsigned char *p, uint64_t v)
{
	put32(p, (uint32_t)v);
	put32(p + 4, (uint32_t)(v >> 32));
}

#define ROTR64(x, n) (((x) >> (n)) | ((x) << (64 - (n))))
#define ROTL32(x, n) (((x) << (n)) | ((x) >> (32 - (n))))

/* ---- BLAKE2b (RFC 7693), unkeyed ---- */

typedef struct {
	uint64_t h[8], total;
	unsigned char buf[128];
	size_t used, outlen;
} b2b;

static const uint64_t b2b_iv[8] = {
	0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL, 0x3c6ef372fe94f82bULL,
	0xa54ff53a5f1d36f1ULL, 0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL,
	0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL
};

static const unsigned char sigma[10][16] = {
	{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 },
	{ 14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3 },
	{ 11, 8, 12, 0, 5, 2, 15, 13, 10, 14, 3, 6, 7, 1, 9, 4 },
	{ 7, 9, 3, 1, 13, 12, 11, 14, 2, 6, 5, 10, 4, 0, 15, 8 },
	{ 9, 0, 5, 7, 2, 4, 10, 15, 14, 1, 11, 12, 6, 8, 3, 13 },
	{ 2, 12, 6, 10, 0, 11, 8, 3, 4, 13, 7, 5, 15, 14, 1, 9 },
	{ 12, 5, 1, 15, 14, 13, 4, 10, 0, 7, 6, 3, 9, 2, 8, 11 },
	{ 13, 11, 7, 14, 12, 1, 3, 9, 5, 0, 15, 4, 8, 6, 2, 10 },
	{ 6, 15, 14, 9, 11, 3, 0, 8, 12, 2, 13, 7, 1, 4, 10, 5 },
	{ 10, 2, 8, 4, 7, 6, 1, 5, 15, 11, 9, 14, 3, 12, 13, 0 }
};

static void
b2b_compress(b2b *s, int last)
{
	uint64_t v[16], m[16];
	int i, r;

	for (i = 0; i < 16; i++)
		m[i] = le64(s->buf + 8 * i);
	for (i = 0; i < 8; i++) {
		v[i] = s->h[i];
		v[i + 8] = b2b_iv[i];
	}
	v[12] ^= s->total;
	if (last)
		v[14] = ~v[14];
#define MIX(a, b, c, d, x, y) do {				\
	v[a] += v[b] + (x); v[d] = ROTR64(v[d] ^ v[a], 32);	\
	v[c] += v[d];       v[b] = ROTR64(v[b] ^ v[c], 24);	\
	v[a] += v[b] + (y); v[d] = ROTR64(v[d] ^ v[a], 16);	\
	v[c] += v[d];       v[b] = ROTR64(v[b] ^ v[c], 63);	\
} while (0)
	for (r = 0; r < 12; r++) {
		const unsigned char *g = sigma[r % 10];

		MIX(0, 4, 8, 12, m[g[0]], m[g[1]]);
		MIX(1, 5, 9, 13, m[g[2]], m[g[3]]);
		MIX(2, 6, 10, 14, m[g[4]], m[g[5]]);
		MIX(3, 7, 11, 15, m[g[6]], m[g[7]]);
		MIX(0, 5, 10, 15, m[g[8]], m[g[9]]);
		MIX(1, 6, 11, 12, m[g[10]], m[g[11]]);
		MIX(2, 7, 8, 13, m[g[12]], m[g[13]]);
		MIX(3, 4, 9, 14, m[g[14]], m[g[15]]);
	}
	for (i = 0; i < 8; i++)
		s->h[i] ^= v[i] ^ v[i + 8];
}

static void
b2b_init(b2b *s, size_t outlen)
{
	memset(s, 0, sizeof(*s));
	memcpy(s->h, b2b_iv, sizeof(s->h));
	s->h[0] ^= 0x01010000UL ^ (uint64_t)outlen;
	s->outlen = outlen;
}

static void
b2b_update(b2b *s, const void *data, size_t len)
{
	const unsigned char *p = data;

	while (len > 0) {
		size_t n;

		if (s->used == sizeof(s->buf)) {	/* more follows */
			s->total += s->used;
			b2b_compress(s, 0);
			s->used = 0;
		}
		n = sizeof(s->buf) - s->used;
		if (n > len)
			n = len;
		memcpy(s->buf + s->used, p, n);
		s->used += n;
		p += n;
		len -= n;
	}
}

static void
b2b_final(b2b *s, unsigned char *out)
{
	unsigned char full[64];
	int i;

	s->total += s->used;
	memset(s->buf + s->used, 0, sizeof(s->buf) - s->used);
	b2b_compress(s, 1);
	for (i = 0; i < 8; i++)
		put64(full + 8 * i, s->h[i]);
	memcpy(out, full, s->outlen);
	wipe(full, sizeof(full));
	wipe(s, sizeof(*s));
}

/* ---- Argon2id, version 0x13, one lane ---- */

typedef struct { uint64_t w[128]; } block;

/* the variable-length hash H' */
static void
long_hash(unsigned char *out, size_t outlen, const void *in, size_t inlen)
{
	unsigned char len[4], v[64];
	b2b s;

	put32(len, (uint32_t)outlen);
	b2b_init(&s, outlen <= 64 ? outlen : 64);
	b2b_update(&s, len, 4);
	b2b_update(&s, in, inlen);
	if (outlen <= 64) {
		b2b_final(&s, out);
		return;
	}
	b2b_final(&s, v);
	memcpy(out, v, 32);
	out += 32;
	outlen -= 32;
	while (outlen > 64) {
		b2b_init(&s, 64);
		b2b_update(&s, v, 64);
		b2b_final(&s, v);
		memcpy(out, v, 32);
		out += 32;
		outlen -= 32;
	}
	b2b_init(&s, outlen);
	b2b_update(&s, v, 64);
	b2b_final(&s, out);
	wipe(v, sizeof(v));
}

#define BLA(x, y) ((x) + (y) + 2 * (uint64_t)(uint32_t)(x) * (uint32_t)(y))
#define GB(a, b, c, d) do {					\
	a = BLA(a, b); d = ROTR64(d ^ a, 32);			\
	c = BLA(c, d); b = ROTR64(b ^ c, 24);			\
	a = BLA(a, b); d = ROTR64(d ^ a, 16);			\
	c = BLA(c, d); b = ROTR64(b ^ c, 63);			\
} while (0)

static void
permute(uint64_t *w, const int *i)
{
#define V(n) w[i[n]]
	GB(V(0), V(4), V(8), V(12));
	GB(V(1), V(5), V(9), V(13));
	GB(V(2), V(6), V(10), V(14));
	GB(V(3), V(7), V(11), V(15));
	GB(V(0), V(5), V(10), V(15));
	GB(V(1), V(6), V(11), V(12));
	GB(V(2), V(7), V(8), V(13));
	GB(V(3), V(4), V(9), V(14));
#undef V
}

/* out = G(x, y), or out ^= G(x, y) */
static void
compress(block *out, const block *x, const block *y, int xor_into)
{
	block r, z;
	int i, j, idx[16];

	for (i = 0; i < 128; i++)
		r.w[i] = x->w[i] ^ y->w[i];
	z = r;
	for (i = 0; i < 8; i++) {		/* rows */
		for (j = 0; j < 16; j++)
			idx[j] = 16 * i + j;
		permute(z.w, idx);
	}
	for (i = 0; i < 8; i++) {		/* columns */
		for (j = 0; j < 8; j++) {
			idx[2 * j] = 16 * j + 2 * i;
			idx[2 * j + 1] = 16 * j + 2 * i + 1;
		}
		permute(z.w, idx);
	}
	for (i = 0; i < 128; i++)
		out->w[i] = (xor_into ? out->w[i] : 0) ^ z.w[i] ^ r.w[i];
}

int
lg_argon2id(unsigned char *out, size_t outlen, const void *pw, size_t pwlen,
    const void *salt, size_t saltlen, unsigned t, unsigned m_kib)
{
	unsigned char h0[72], word[4], bytes[1024];
	uint32_t params[6], q, seg, pass, slice, i;
	block *B, zero, input, addr;
	b2b s;
	int k;

	if (t < 1 || m_kib < 8 || outlen < 4)
		return -1;
	q = m_kib - m_kib % 4;
	seg = q / 4;
	B = malloc((size_t)q * sizeof(*B));
	if (B == NULL)
		return -1;

	params[0] = 1;			/* lanes */
	params[1] = (uint32_t)outlen;
	params[2] = m_kib;
	params[3] = t;
	params[4] = 0x13;
	params[5] = 2;			/* Argon2id */
	b2b_init(&s, 64);
	for (k = 0; k < 6; k++) {
		put32(word, params[k]);
		b2b_update(&s, word, 4);
	}
	put32(word, (uint32_t)pwlen);
	b2b_update(&s, word, 4);
	b2b_update(&s, pw, pwlen);
	put32(word, (uint32_t)saltlen);
	b2b_update(&s, word, 4);
	b2b_update(&s, salt, saltlen);
	put32(word, 0);
	b2b_update(&s, word, 4);	/* no secret */
	b2b_update(&s, word, 4);	/* no associated data */
	b2b_final(&s, h0);

	for (i = 0; i < 2; i++) {
		put32(h0 + 64, i);
		put32(h0 + 68, 0);
		long_hash(bytes, sizeof(bytes), h0, sizeof(h0));
		for (k = 0; k < 128; k++)
			B[i].w[k] = le64(bytes + 8 * k);
	}

	memset(&zero, 0, sizeof(zero));
	for (pass = 0; pass < t; pass++)
	for (slice = 0; slice < 4; slice++) {
		int independent = pass == 0 && slice < 2;
		uint32_t first = pass == 0 && slice == 0 ? 2 : 0;

		memset(&input, 0, sizeof(input));
		input.w[0] = pass;
		input.w[2] = slice;
		input.w[3] = q;
		input.w[4] = t;
		input.w[5] = 2;
		for (i = first; i < seg; i++) {
			uint32_t cur = slice * seg + i;
			uint32_t prev = cur == 0 ? q - 1 : cur - 1;
			uint32_t area, start, ref;
			uint64_t j1, x;

			if (independent && (i == first || i % 128 == 0)) {
				input.w[6]++;
				compress(&addr, &zero, &input, 0);
				compress(&addr, &zero, &addr, 0);
			}
			j1 = (uint32_t)(independent ? addr.w[i % 128] :
			    B[prev].w[0]);
			if (pass == 0) {
				area = cur - 1;
				start = 0;
			} else {
				area = q - seg + i - 1;
				start = slice == 3 ? 0 : (slice + 1) * seg;
			}
			x = j1 * j1 >> 32;
			ref = (uint32_t)((start + (area - 1 -
			    ((uint64_t)area * x >> 32))) % q);
			compress(&B[cur], &B[prev], &B[ref], pass > 0);
		}
	}

	for (k = 0; k < 128; k++)
		put64(bytes + 8 * k, B[q - 1].w[k]);
	long_hash(out, outlen, bytes, sizeof(bytes));
	wipe(B, (size_t)q * sizeof(*B));
	free(B);
	wipe(h0, sizeof(h0));
	wipe(bytes, sizeof(bytes));
	return 0;
}

/* ---- ChaCha20 and Poly1305 (RFC 8439) ---- */

static void
chacha_block(unsigned char out[64], const unsigned char key[32],
    uint32_t counter, const unsigned char nonce[12])
{
	uint32_t s[16], x[16];
	int i;

	s[0] = 0x61707865; s[1] = 0x3320646e;
	s[2] = 0x79622d32; s[3] = 0x6b206574;
	for (i = 0; i < 8; i++)
		s[4 + i] = le32(key + 4 * i);
	s[12] = counter;
	for (i = 0; i < 3; i++)
		s[13 + i] = le32(nonce + 4 * i);
	memcpy(x, s, sizeof(x));
#define QR(a, b, c, d) do {				\
	x[a] += x[b]; x[d] = ROTL32(x[d] ^ x[a], 16);	\
	x[c] += x[d]; x[b] = ROTL32(x[b] ^ x[c], 12);	\
	x[a] += x[b]; x[d] = ROTL32(x[d] ^ x[a], 8);	\
	x[c] += x[d]; x[b] = ROTL32(x[b] ^ x[c], 7);	\
} while (0)
	for (i = 0; i < 10; i++) {
		QR(0, 4, 8, 12); QR(1, 5, 9, 13);
		QR(2, 6, 10, 14); QR(3, 7, 11, 15);
		QR(0, 5, 10, 15); QR(1, 6, 11, 12);
		QR(2, 7, 8, 13); QR(3, 4, 9, 14);
	}
	for (i = 0; i < 16; i++)
		put32(out + 4 * i, x[i] + s[i]);
	wipe(s, sizeof(s));
	wipe(x, sizeof(x));
}

static void
chacha_xor(unsigned char *p, size_t len, const unsigned char key[32],
    const unsigned char nonce[12])
{
	unsigned char ks[64];
	uint32_t counter = 1;
	size_t i;

	for (i = 0; i < len; i++) {
		if (i % 64 == 0)
			chacha_block(ks, key, counter++, nonce);
		p[i] ^= ks[i % 64];
	}
	wipe(ks, sizeof(ks));
}

typedef struct { uint32_t r[5], h[5]; } poly;

/* absorb data, zero-padded to a multiple of 16 (as the AEAD requires) */
static void
poly_padded(poly *st, const unsigned char *m, size_t len)
{
	const uint32_t *r = st->r;
	uint32_t *h = st->h;

	while (len > 0) {
		unsigned char b[16] = { 0 };
		size_t n = len < 16 ? len : 16;
		uint64_t d[5], c = 0;
		int i, j;

		memcpy(b, m, n);
		h[0] += le32(b) & 0x3ffffff;
		h[1] += (le32(b + 3) >> 2) & 0x3ffffff;
		h[2] += (le32(b + 6) >> 4) & 0x3ffffff;
		h[3] += (le32(b + 9) >> 6) & 0x3ffffff;
		h[4] += (le32(b + 12) >> 8) | (1UL << 24);
		for (i = 0; i < 5; i++) {
			d[i] = 0;
			for (j = 0; j < 5; j++)	/* 2^130 = 5 (mod p) */
				d[i] += (uint64_t)h[j] * (j <= i ? r[i - j] :
				    r[5 + i - j] * 5);
		}
		for (i = 0; i < 5; i++) {
			d[i] += c;
			h[i] = (uint32_t)d[i] & 0x3ffffff;
			c = d[i] >> 26;
		}
		h[0] += (uint32_t)c * 5;
		h[1] += h[0] >> 26;
		h[0] &= 0x3ffffff;
		m += n;
		len -= n;
	}
}

static void
poly_tag(unsigned char tag[16], poly *st, const unsigned char s[16])
{
	uint32_t *h = st->h, g[5], c, mask, w[4];
	uint64_t f = 0;
	int i;

	for (i = 1; i < 5; i++) {
		h[i] += h[i - 1] >> 26;
		h[i - 1] &= 0x3ffffff;
	}
	h[0] += (h[4] >> 26) * 5;
	h[4] &= 0x3ffffff;
	h[1] += h[0] >> 26;
	h[0] &= 0x3ffffff;

	c = 5;				/* g = h - p */
	for (i = 0; i < 4; i++) {
		g[i] = h[i] + c;
		c = g[i] >> 26;
		g[i] &= 0x3ffffff;
	}
	g[4] = h[4] + c - (1UL << 26);
	mask = (g[4] >> 31) - 1;	/* all ones when h >= p */
	for (i = 0; i < 5; i++)
		h[i] = (h[i] & ~mask) | (g[i] & mask);

	w[0] = h[0] | h[1] << 26;
	w[1] = h[1] >> 6 | h[2] << 20;
	w[2] = h[2] >> 12 | h[3] << 14;
	w[3] = h[3] >> 18 | h[4] << 8;
	for (i = 0; i < 4; i++) {
		f += (uint64_t)w[i] + le32(s + 4 * i);
		put32(tag + 4 * i, (uint32_t)f);
		f >>= 32;
	}
}

static void
aead_tag(unsigned char tag[16], const unsigned char key[32],
    const unsigned char nonce[12], const void *aad, size_t aadlen,
    const unsigned char *ct, size_t len)
{
	unsigned char otk[64], lens[16];
	poly st;

	chacha_block(otk, key, 0, nonce);
	memset(&st, 0, sizeof(st));
	st.r[0] = le32(otk) & 0x3ffffff;
	st.r[1] = (le32(otk + 3) >> 2) & 0x3ffff03;
	st.r[2] = (le32(otk + 6) >> 4) & 0x3ffc0ff;
	st.r[3] = (le32(otk + 9) >> 6) & 0x3f03fff;
	st.r[4] = (le32(otk + 12) >> 8) & 0x00fffff;
	put64(lens, aadlen);
	put64(lens + 8, len);
	poly_padded(&st, aad, aadlen);
	poly_padded(&st, ct, len);
	poly_padded(&st, lens, sizeof(lens));
	poly_tag(tag, &st, otk + 16);
	wipe(otk, sizeof(otk));
	wipe(&st, sizeof(st));
}

void
lg_aead_seal(const unsigned char key[32], const unsigned char nonce[12],
    const void *aad, size_t aadlen, unsigned char *buf, size_t len,
    unsigned char tag[16])
{
	chacha_xor(buf, len, key, nonce);
	aead_tag(tag, key, nonce, aad, aadlen, buf, len);
}

int
lg_aead_open(const unsigned char key[32], const unsigned char nonce[12],
    const void *aad, size_t aadlen, unsigned char *buf, size_t len,
    const unsigned char tag[16])
{
	unsigned char want[16], diff = 0;
	int i;

	aead_tag(want, key, nonce, aad, aadlen, buf, len);
	for (i = 0; i < 16; i++)
		diff |= want[i] ^ tag[i];
	if (diff)
		return -1;
	chacha_xor(buf, len, key, nonce);
	return 0;
}

/* ---- known answers (made with an independent implementation) ---- */

int
lg_strong_selftest(void)
{
	static const unsigned char kdf[32] = {
		0x8b, 0xa3, 0xfa, 0x70, 0x2b, 0xd2, 0xc0, 0x8f,
		0xc6, 0xa7, 0x83, 0x0e, 0xde, 0x5f, 0x30, 0xbe,
		0x3a, 0x17, 0x51, 0xed, 0x49, 0x2f, 0x31, 0xcd,
		0x7d, 0x76, 0xa0, 0xa4, 0x80, 0x72, 0x5b, 0x5a
	};
	static const unsigned char sealed[92] = {
		0xc5, 0x9a, 0x7a, 0x70, 0x6e, 0x62, 0xc0, 0x33,
		0xc4, 0xa3, 0x4c, 0x87, 0xea, 0x72, 0x60, 0x04,
		0xe9, 0x16, 0xdd, 0x95, 0x3c, 0x15, 0xd9, 0x99,
		0x8d, 0xf9, 0x40, 0xb2, 0x1b, 0xe0, 0xc7, 0x52,
		0x9f, 0xf7, 0x49, 0x81, 0xc8, 0x3e, 0xfd, 0xf9,
		0x45, 0x42, 0x31, 0xad, 0x00, 0xe7, 0xfc, 0x03,
		0x0d, 0xf0, 0xdb, 0x1b, 0x93, 0x4f, 0x98, 0xfd,
		0x7d, 0xca, 0xb4, 0x66, 0xe4, 0x6f, 0xf5, 0xb8,
		0x16, 0x0f, 0xd2, 0xed, 0x84, 0x7a, 0x5f, 0x9e,
		0xa1, 0x64, 0x63, 0x9c, 0xbe, 0xf9, 0x38, 0xee,
		0x74, 0xbf, 0x59, 0x55, 0x3c, 0xbe, 0x13, 0xb0,
		0x9f, 0x5f, 0xb1, 0xbd
	};
	static const char msg[] = "LarpGuess strong format known answer. "
	    "LarpGuess strong format known answer. ";
	unsigned char key[32], nonce[12], out[32], buf[sizeof(msg) - 1], tag[16];
	int i;

	for (i = 0; i < 32; i++)
		key[i] = (unsigned char)i;
	for (i = 0; i < 12; i++)
		nonce[i] = (unsigned char)i;
	if (lg_argon2id(out, sizeof(out), "password", 8, "saltsaltsaltsalt", 16,
	    2, 64) != 0 || memcmp(out, kdf, sizeof(out)) != 0)
		return -1;
	memcpy(buf, msg, sizeof(buf));
	lg_aead_seal(key, nonce, "aad", 3, buf, sizeof(buf), tag);
	if (memcmp(buf, sealed, sizeof(buf)) != 0 ||
	    memcmp(tag, sealed + sizeof(buf), 16) != 0)
		return -1;
	if (lg_aead_open(key, nonce, "aad", 3, buf, sizeof(buf), tag) != 0 ||
	    memcmp(buf, msg, sizeof(buf)) != 0)
		return -1;
	tag[0] ^= 1;
	return lg_aead_open(key, nonce, "aad", 3, buf, sizeof(buf), tag) == -1 ?
	    0 : -1;
}

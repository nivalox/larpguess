#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "larp.h"
#include "ed25519.h"		/* lg_sha512 */
#include "sig.h"		/* LGS_MAXTOTAL */
#include "compat.h"		/* lg_random */
#include "strong.h"

#define LGO_DOMAIN	"larpguess-only-v1"
#define LGO_ROUNDS	100000
#define LGO_BLOCKS	(1UL << 18)	/* 64 bytes each: 16 MiB */

/* --strong. These are part of the format: changing one needs a new label. */
#define STRONG_LABEL	"larpguess-strong-v1"
#define STRONG_T	3
#define STRONG_KIB	65536
#define STRONG_TAGLEN	16
#define STRONG_OVERHEAD	(LGO_SALTLEN + STRONG_TAGLEN)

static void
wipe(void *p, size_t n)
{
	volatile unsigned char *v = p;

	while (n--)
		*v++ = 0;
}

void
lgo_wipe(lgo_keys *k)
{
	wipe(k, sizeof(*k));
}

/* out = SHA-512(a || b) */
static void
hash2(unsigned char out[64], const void *a, size_t alen, const void *b,
    size_t blen)
{
	unsigned char *buf = malloc(alen + blen);

	if (buf == NULL) {
		perror("malloc");
		exit(1);
	}
	memcpy(buf, a, alen);
	memcpy(buf + alen, b, blen);
	lg_sha512(out, buf, alen + blen);
	wipe(buf, alen + blen);
	free(buf);
}

void
lgo_derive(const char *pass, lgo_keys *k)
{
	unsigned char master[64], h[64];
	int i;

	hash2(master, LGO_DOMAIN, sizeof(LGO_DOMAIN), pass, strlen(pass));
	for (i = 1; i < LGO_ROUNDS; i++)
		hash2(master, master, sizeof(master), pass, strlen(pass));

	hash2(h, master, sizeof(master), "place", 5);
	for (i = 0; i < 32; i++)
		snprintf(k->place + 2 * i, 3, "%02x", h[i]);
	hash2(k->enc, master, sizeof(master), "enc", 3);
	hash2(k->mac, master, sizeof(master), "mac", 3);
	wipe(master, sizeof(master));
	wipe(h, sizeof(h));
}

/*
 * Per-message keys: a memory-hard mix (scrypt's ROMix shape over SHA-512)
 * of the passphrase keys and the message salt, so guesses can't be
 * precomputed and each one costs 16 MiB.
 */
static void
salted(const lgo_keys *k, const unsigned char *salt, lgo_keys *m)
{
	unsigned char x[64], *v = malloc(LGO_BLOCKS * 64);
	unsigned long i, j;
	int b;

	if (v == NULL) {
		perror("malloc");
		exit(1);
	}
	hash2(x, k->enc, sizeof(k->enc), salt, LGO_SALTLEN);
	for (i = 0; i < LGO_BLOCKS; i++) {
		memcpy(v + 64 * i, x, 64);
		lg_sha512(x, x, 64);
	}
	for (i = 0; i < LGO_BLOCKS; i++) {
		j = (x[0] | (unsigned long)x[1] << 8 |
		    (unsigned long)x[2] << 16) % LGO_BLOCKS;
		for (b = 0; b < 64; b++)
			x[b] ^= v[64 * j + b];
		lg_sha512(x, x, 64);
	}
	hash2(m->enc, x, sizeof(x), "enc", 3);
	hash2(m->mac, x, sizeof(x), k->mac, sizeof(k->mac));
	wipe(x, sizeof(x));
	wipe(v, LGO_BLOCKS * 64);
	free(v);
}

/* HMAC-SHA512 */
static void
hmac(unsigned char out[64], const unsigned char key[64],
    const unsigned char *m, size_t len)
{
	unsigned char ipad[128], opad[128], inner[64];
	int i;

	for (i = 0; i < 128; i++) {
		ipad[i] = (i < 64 ? key[i] : 0) ^ 0x36;
		opad[i] = (i < 64 ? key[i] : 0) ^ 0x5c;
	}
	hash2(inner, ipad, sizeof(ipad), m, len);
	hash2(out, opad, sizeof(opad), inner, sizeof(inner));
}

static void
crypt_stream(const lgo_keys *k, const unsigned char *salt,
    unsigned char *p, size_t len)
{
	unsigned char in[LGO_SALTLEN + 4], block[64];
	size_t i;

	memcpy(in, salt, LGO_SALTLEN);
	for (i = 0; i < len; i++) {
		if (i % 64 == 0) {
			size_t n = i / 64;
			int j;

			for (j = 0; j < 4; j++)
				in[LGO_SALTLEN + j] = (n >> (8 * j)) & 0xff;
			hash2(block, k->enc, sizeof(k->enc), in, sizeof(in));
		}
		p[i] ^= block[i % 64];
	}
}

unsigned char *
lgo_seal(const lgo_keys *k, const unsigned char *msg, size_t len,
    size_t *outlen, const char **err)
{
	unsigned char *out, tag[64];
	lgo_keys m;

	if (len > LGS_MAXTOTAL - LGO_OVERHEAD) {
		*err = "message too large for --larponly";
		return NULL;
	}
	out = malloc(len + LGO_OVERHEAD);
	if (out == NULL || lg_random(out, LGO_SALTLEN) != 0) {
		free(out);
		*err = "out of memory, or no random numbers available";
		return NULL;
	}
	memcpy(out + LGO_SALTLEN, msg, len);
	salted(k, out, &m);
	crypt_stream(&m, out, out + LGO_SALTLEN, len);
	hmac(tag, m.mac, out, LGO_SALTLEN + len);
	lgo_wipe(&m);
	memcpy(out + LGO_SALTLEN + len, tag, LGO_TAGLEN);
	*outlen = len + LGO_OVERHEAD;
	return out;
}

/* key (32) and nonce (12) for one --strong message; the salt is random, so
 * the pair is never reused */
static int
strong_key(const lgo_keys *k, const unsigned char *salt, unsigned char km[44])
{
	if (lg_argon2id(km, 44, k->enc, sizeof(k->enc), salt, LGO_SALTLEN,
	    STRONG_T, STRONG_KIB) == 0)
		return 0;
	fprintf(stderr, "larpguess: not enough memory (64 MiB) for a "
	    "--strong payload\n");
	return -1;
}

unsigned char *
lgo_seal_strong(const lgo_keys *k, const unsigned char *msg, size_t len,
    size_t *outlen, const char **err)
{
	unsigned char *out, km[44];

	if (len > LGS_MAXTOTAL - STRONG_OVERHEAD) {
		*err = "message too large for --strong";
		return NULL;
	}
	out = malloc(len + STRONG_OVERHEAD);
	if (out == NULL || lg_random(out, LGO_SALTLEN) != 0 ||
	    strong_key(k, out, km) != 0) {
		free(out);
		*err = "out of memory, or no random numbers available";
		return NULL;
	}
	memcpy(out + LGO_SALTLEN, msg, len);
	lg_aead_seal(km, km + 32, STRONG_LABEL, sizeof(STRONG_LABEL) - 1,
	    out + LGO_SALTLEN, len, out + LGO_SALTLEN + len);
	wipe(km, sizeof(km));
	*outlen = len + STRONG_OVERHEAD;
	return out;
}

static int
open_strong(const lgo_keys *k, unsigned char *data, size_t len, size_t *msglen)
{
	unsigned char km[44];
	size_t n;
	int rc;

	if (len < STRONG_OVERHEAD)
		return -1;
	n = len - STRONG_OVERHEAD;
	if (strong_key(k, data, km) != 0)
		return -1;
	rc = lg_aead_open(km, km + 32, STRONG_LABEL, sizeof(STRONG_LABEL) - 1,
	    data + LGO_SALTLEN, n, data + LGO_SALTLEN + n);
	wipe(km, sizeof(km));
	if (rc != 0)
		return -1;
	memmove(data, data + LGO_SALTLEN, n);
	*msglen = n;
	return 0;
}

static int
check_tag(const lgo_keys *k, const unsigned char *data, size_t n)
{
	unsigned char tag[64], diff = 0;
	int i;

	hmac(tag, k->mac, data, LGO_SALTLEN + n);
	for (i = 0; i < LGO_TAGLEN; i++)
		diff |= tag[i] ^ data[LGO_SALTLEN + n + i];
	return diff ? -1 : 0;
}

int
lgo_open(const lgo_keys *k, unsigned char *data, size_t len, size_t *msglen)
{
	lgo_keys m;
	size_t n;

	if (len < LGO_OVERHEAD)	/* too short for the older format */
		return open_strong(k, data, len, msglen);
	n = len - LGO_OVERHEAD;
	salted(k, data, &m);
	if (check_tag(&m, data, n) != 0) {
		/* payloads made by 0.6.5 use the unsalted keys */
		m = *k;
		if (check_tag(&m, data, n) != 0) {
			lgo_wipe(&m);
			return open_strong(k, data, len, msglen);
		}
	}
	crypt_stream(&m, data, data + LGO_SALTLEN, n);
	lgo_wipe(&m);
	memmove(data, data + LGO_SALTLEN, n);
	*msglen = n;
	return 0;
}

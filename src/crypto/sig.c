#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "sig.h"
#include "compat.h"

#define TRAILER_MAGIC	"LGS1"
#define FL_STAMP	0x01
#define FL_SIG		0x02
#define SEC_HDR		"larpguess-ed25519-secret-v1"
#define PUB_HDR		"larpguess-ed25519-public-v1"

static void
tohex(const unsigned char *b, size_t n, char *out)
{
	static const char hx[] = "0123456789abcdef";
	size_t i;

	for (i = 0; i < n; i++) {
		out[2 * i] = hx[b[i] >> 4];
		out[2 * i + 1] = hx[b[i] & 15];
	}
	out[2 * n] = '\0';
}

static int
fromhex(const char *s, unsigned char *b, size_t n)
{
	size_t i;

	for (i = 0; i < 2 * n; i++) {
		char c = s[i];
		if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
		    (c >= 'A' && c <= 'F')))
			return -1;
	}
	if (s[2 * n] != '\0' && s[2 * n] != '\n' && s[2 * n] != '\r' &&
	    s[2 * n] != ' ')
		return -1;
	for (i = 0; i < n; i++) {
		unsigned v;
		char t[3] = { s[2 * i], s[2 * i + 1], 0 };

		sscanf(t, "%x", &v);
		b[i] = (unsigned char)v;
	}
	return 0;
}

void
lgs_fingerprint(const unsigned char pub[ED_PUBLEN], char *out, size_t n)
{
	unsigned char h[64];
	char hex[129];

	lg_sha512(h, pub, ED_PUBLEN);
	tohex(h, 8, hex);			/* 16 hex chars */
	snprintf(out, n, "%.4s-%.4s-%.4s-%.4s", hex, hex + 4, hex + 8, hex + 12);
}

static int
write_keyfile(const char *path, const char *hdr, const unsigned char *b,
    size_t n, int private)
{
	char hex[129];
	FILE *f = private ? lg_create_private(path) : fopen(path, "wb");

	if (f == NULL)
		return -1;
	tohex(b, n, hex);
	if (fprintf(f, "%s\n%s\n", hdr, hex) < 0 || fclose(f) != 0)
		return -1;
	return 0;
}

int
lgs_keygen(const char *base, char *fp, size_t fplen)
{
	unsigned char seed[ED_SEEDLEN], pub[ED_PUBLEN];
	char skey[1024], pkey[1024];
	FILE *probe;

	if (snprintf(skey, sizeof(skey), "%s.key", base) >= (int)sizeof(skey) ||
	    snprintf(pkey, sizeof(pkey), "%s.pub", base) >= (int)sizeof(pkey)) {
		errno = ENAMETOOLONG;
		return -1;
	}
	if ((probe = fopen(pkey, "rb")) != NULL) {
		fclose(probe);
		errno = EEXIST;
		return -1;
	}
	if (lg_random(seed, sizeof(seed)) != 0) {
		errno = EIO;
		return -1;
	}
	lg_ed25519_pubkey(pub, seed);
	if (write_keyfile(skey, SEC_HDR, seed, sizeof(seed), 1) != 0) {
		memset(seed, 0, sizeof(seed));
		return -1;
	}
	if (write_keyfile(pkey, PUB_HDR, pub, sizeof(pub), 0) != 0) {
		memset(seed, 0, sizeof(seed));
		remove(skey);
		return -1;
	}
	memset(seed, 0, sizeof(seed));
	lgs_fingerprint(pub, fp, fplen);
	return 0;
}

static int
load_keyfile(const char *path, const char *hdr, unsigned char *out, size_t n)
{
	char l1[128], l2[256];
	FILE *f = fopen(path, "rb");
	int rc = -2;			/* -1 = cannot open, -2 = bad format */

	if (f == NULL)
		return -1;
	if (fgets(l1, sizeof(l1), f) != NULL && fgets(l2, sizeof(l2), f) != NULL) {
		size_t k = strlen(l1);

		while (k > 0 && (l1[k - 1] == '\n' || l1[k - 1] == '\r'))
			l1[--k] = '\0';
		if (!strcmp(l1, hdr) && fromhex(l2, out, n) == 0)
			rc = 0;
	}
	fclose(f);
	memset(l2, 0, sizeof(l2));
	return rc;
}

int
lgs_load_secret(const char *path, unsigned char seed[ED_SEEDLEN])
{
	return load_keyfile(path, SEC_HDR, seed, ED_SEEDLEN);
}

int
lgs_load_public(const char *path, unsigned char pub[ED_PUBLEN])
{
	return load_keyfile(path, PUB_HDR, pub, ED_PUBLEN);
}

/* what is signed: domain tag, stamp (length-prefixed), message */
static unsigned char *
signed_blob(const unsigned char *msg, size_t mlen, const char *stamp,
    size_t slen, size_t *outlen)
{
	static const char tag[] = "larpguess-sig-v1";	/* + NUL */
	size_t tl = sizeof(tag), n = tl + 1 + slen + mlen;
	unsigned char *b = malloc(n);

	if (b == NULL)
		return NULL;
	memcpy(b, tag, tl);
	b[tl] = (unsigned char)slen;
	if (slen)
		memcpy(b + tl + 1, stamp, slen);
	if (mlen)
		memcpy(b + tl + 1 + slen, msg, mlen);
	*outlen = n;
	return b;
}

unsigned char *
lgs_build(const unsigned char *msg, size_t mlen, const char *stamp,
    const unsigned char *seed, size_t *outlen, const char **err)
{
	size_t slen = stamp ? strlen(stamp) : 0;
	size_t blen, tlen, total;
	unsigned char *out, *p;
	unsigned char flags = 0;

	if (slen > LGS_MAXSTAMP) {
		*err = "the signature text is too long (max 200 bytes)";
		return NULL;
	}
	if (stamp)
		flags |= FL_STAMP;
	if (seed)
		flags |= FL_SIG;
	blen = 2 + slen + (seed ? ED_PUBLEN + ED_SIGLEN : 0);
	tlen = blen + 2 + 4;
	total = mlen + tlen;
	if (total > LGS_MAXTOTAL) {
		*err = "message plus signature is larger than 65535 bytes";
		return NULL;
	}
	out = malloc(total);
	if (out == NULL) {
		*err = "out of memory";
		return NULL;
	}
	if (mlen)
		memcpy(out, msg, mlen);
	p = out + mlen;
	*p++ = flags;
	*p++ = (unsigned char)slen;
	if (slen) {
		memcpy(p, stamp, slen);
		p += slen;
	}
	if (seed) {
		size_t bl;
		unsigned char *blob = signed_blob(msg, mlen, stamp, slen, &bl);

		if (blob == NULL) {
			free(out);
			*err = "out of memory";
			return NULL;
		}
		lg_ed25519_pubkey(p, seed);
		lg_ed25519_sign(p + ED_PUBLEN, blob, bl, seed);
		free(blob);
		p += ED_PUBLEN + ED_SIGLEN;
	}
	*p++ = (unsigned char)(blen & 0xff);
	*p++ = (unsigned char)(blen >> 8);
	memcpy(p, TRAILER_MAGIC, 4);
	*outlen = total;
	return out;
}

/* ---- public payload frame ----------------------------------------------- */

#define PUB_MAGIC	"LGP1"

static unsigned long
crc32_buf(const unsigned char *b, size_t n)
{
	unsigned long c = 0xffffffffUL;
	size_t i;
	int k;

	for (i = 0; i < n; i++) {
		c ^= b[i];
		for (k = 0; k < 8; k++)
			c = (c & 1) ? (c >> 1) ^ 0xedb88320UL : c >> 1;
	}
	return c ^ 0xffffffffUL;
}

unsigned char *
lgs_pub_wrap(const unsigned char *payload, size_t len, size_t *outlen,
    const char **err)
{
	unsigned char *out;
	unsigned long crc;
	size_t total = len + LGS_PUB_OVERHEAD;

	if (total > LGS_MAXTOTAL) {
		*err = "message plus signature and public frame is larger than 65535 bytes";
		return NULL;
	}
	out = malloc(total);
	if (out == NULL) {
		*err = "out of memory";
		return NULL;
	}
	memcpy(out, PUB_MAGIC, 4);
	if (len)
		memcpy(out + 4, payload, len);
	crc = crc32_buf(out, 4 + len);
	out[4 + len] = (unsigned char)(crc & 0xff);
	out[5 + len] = (unsigned char)((crc >> 8) & 0xff);
	out[6 + len] = (unsigned char)((crc >> 16) & 0xff);
	out[7 + len] = (unsigned char)((crc >> 24) & 0xff);
	*outlen = total;
	return out;
}

int
lgs_pub_unwrap(const unsigned char *d, size_t len, const unsigned char **inner,
    size_t *innerlen)
{
	unsigned long want, got;

	if (len < LGS_PUB_OVERHEAD || memcmp(d, PUB_MAGIC, 4) != 0)
		return LGP_NOT_PUBLIC;
	want = (unsigned long)d[len - 4] | ((unsigned long)d[len - 3] << 8) |
	    ((unsigned long)d[len - 2] << 16) | ((unsigned long)d[len - 1] << 24);
	got = crc32_buf(d, len - 4);
	if (got != want)
		return LGP_DAMAGED;
	*inner = d + 4;
	*innerlen = len - LGS_PUB_OVERHEAD;
	return LGP_OK;
}

int
lgs_parse(const unsigned char *d, size_t len, lgs_info *in)
{
	size_t blen, mlen, slen;
	const unsigned char *b;
	unsigned char flags;

	memset(in, 0, sizeof(*in));
	in->msglen = len;
	if (len < 6 + 2 || memcmp(d + len - 4, TRAILER_MAGIC, 4) != 0)
		return 0;
	blen = d[len - 6] | ((size_t)d[len - 5] << 8);
	if (blen < 2 || blen + 6 > len)
		return 0;
	mlen = len - 6 - blen;
	b = d + mlen;
	flags = b[0];
	slen = b[1];
	if (slen > LGS_MAXSTAMP)	/* would overflow in->stamp */
		return 0;
	if ((flags & ~(FL_STAMP | FL_SIG)) != 0 || flags == 0)
		return 0;
	if (!(flags & FL_STAMP) && slen != 0)
		return 0;
	if (blen != 2 + slen + ((flags & FL_SIG) ? ED_PUBLEN + ED_SIGLEN : 0))
		return 0;

	in->msglen = mlen;
	if (flags & FL_STAMP) {
		memcpy(in->stamp, b + 2, slen);
		in->stamp[slen] = '\0';
		in->has_stamp = 1;
	}
	if (flags & FL_SIG) {
		size_t bl;
		unsigned char *blob;

		memcpy(in->pub, b + 2 + slen, ED_PUBLEN);
		memcpy(in->sig, b + 2 + slen + ED_PUBLEN, ED_SIGLEN);
		in->has_sig = 1;
		blob = signed_blob(d, mlen, in->stamp, slen, &bl);
		if (blob != NULL) {
			in->valid = lg_ed25519_verify(in->sig, blob, bl, in->pub) == 0;
			free(blob);
		}
	}
	return 1;
}

/* ---- self test: SHA-512 and RFC 8032 known answers ---------------------- */

static int
hexeq(const unsigned char *b, size_t n, const char *hex)
{
	char out[200];

	tohex(b, n, out);
	return strcmp(out, hex) == 0;
}

/* public frame + tamper checks, all in memory */
static int
selftest_public(void)
{
	static const char *skhex =
	    "9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60";
	static const unsigned char msg[] = "the exact bytes that are signed";
	const size_t mlen = sizeof(msg) - 1;
	unsigned char seed[32], *pay = NULL, *env = NULL, *env2 = NULL, *mod = NULL;
	const unsigned char *inner;
	size_t plen = 0, elen = 0, e2len = 0, ilen;
	const char *err;
	lgs_info si;
	int bad = 0;

	fromhex(skhex, seed, 32);
	pay = lgs_build(msg, mlen, "stamp", seed, &plen, &err);
	if (pay != NULL)
		env = lgs_pub_wrap(pay, plen, &elen, &err);
	if (pay == NULL || env == NULL)
		return 1;

	/* intact: frame opens, payload is byte-identical, signature verifies */
	if (lgs_pub_unwrap(env, elen, &inner, &ilen) != LGP_OK || ilen != plen ||
	    memcmp(inner, pay, plen) != 0)
		bad++;
	else if (!lgs_parse(inner, ilen, &si) || !si.has_sig || !si.valid ||
	    si.msglen != mlen)
		bad++;

	/* a flipped bit anywhere in the frame is rejected as damaged */
	env[6] ^= 1;
	if (lgs_pub_unwrap(env, elen, &inner, &ilen) != LGP_DAMAGED)
		bad++;
	env[6] ^= 1;
	env[elen - 1] ^= 0x80;
	if (lgs_pub_unwrap(env, elen, &inner, &ilen) != LGP_DAMAGED)
		bad++;
	env[elen - 1] ^= 0x80;

	/* truncated, too short, not framed at all */
	if (lgs_pub_unwrap(env, elen - 1, &inner, &ilen) != LGP_DAMAGED)
		bad++;
	if (lgs_pub_unwrap(env, LGS_PUB_OVERHEAD - 1, &inner, &ilen) != LGP_NOT_PUBLIC)
		bad++;
	if (lgs_pub_unwrap(pay, plen, &inner, &ilen) != LGP_NOT_PUBLIC)
		bad++;

	/* modified message, frame re-sealed with a correct CRC: the frame
	 * opens (it is only an error check), but the signature must not */
	mod = malloc(plen);
	if (mod == NULL)
		return bad + 1;
	memcpy(mod, pay, plen);
	mod[3] ^= 0x20;
	env2 = lgs_pub_wrap(mod, plen, &e2len, &err);
	if (env2 == NULL || lgs_pub_unwrap(env2, e2len, &inner, &ilen) != LGP_OK)
		bad++;
	else if (!lgs_parse(inner, ilen, &si) || !si.has_sig || si.valid)
		bad++;
	free(env2);

	/* modified stamp, replaced public key, truncated message: all invalid */
	memcpy(mod, pay, plen);
	mod[mlen + 3] ^= 1;				/* stamp text */
	if (!lgs_parse(mod, plen, &si) || si.valid)
		bad++;
	memcpy(mod, pay, plen);
	mod[mlen + 2 + 5] ^= 1;			/* embedded public key */
	if (!lgs_parse(mod, plen, &si) || si.valid)
		bad++;
	memcpy(mod, pay, plen);
	mod[mlen + 2 + 5 + ED_PUBLEN + 7] ^= 1;		/* signature */
	if (!lgs_parse(mod, plen, &si) || si.valid)
		bad++;

	/* a frame must carry at most 65535 bytes */
	free(pay);
	pay = malloc(LGS_MAXTOTAL);
	if (pay != NULL) {
		memset(pay, 'x', LGS_MAXTOTAL);
		if (lgs_pub_wrap(pay, LGS_MAXTOTAL - LGS_PUB_OVERHEAD + 1, &e2len, &err) != NULL)
			bad++;
		env2 = lgs_pub_wrap(pay, LGS_MAXTOTAL - LGS_PUB_OVERHEAD, &e2len, &err);
		if (env2 == NULL || e2len != LGS_MAXTOTAL)
			bad++;
		free(env2);
	}
	free(pay);
	free(env);
	free(mod);
	return bad;
}

int
lgs_selftest(void)
{
	static const char *sk[2] = {
	    "9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60",
	    "4ccd089b28ff96da9db6c346ec114e0f5b8a319f35aba624da8cf6ed4fb8a6fb" };
	static const char *pkx[2] = {
	    "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a",
	    "3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c" };
	static const char *sgx[2] = {
	    "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b",
	    "92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00" };
	static const unsigned char m2[1] = { 0x72 };
	unsigned char h[64], seed[32], pk[32], sg[64];
	int i, bad = 0;

	lg_sha512(h, (const unsigned char *)"abc", 3);
	if (!hexeq(h, 64, "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a"
	    "2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f"))
		bad++;
	for (i = 0; i < 2; i++) {
		const unsigned char *m = i ? m2 : (const unsigned char *)"";
		size_t n = i ? 1 : 0;

		fromhex(sk[i], seed, 32);
		lg_ed25519_pubkey(pk, seed);
		lg_ed25519_sign(sg, m, n, seed);
		if (!hexeq(pk, 32, pkx[i]) || !hexeq(sg, 64, sgx[i]) ||
		    lg_ed25519_verify(sg, m, n, pk) != 0)
			bad++;
		sg[5] ^= 1;
		if (lg_ed25519_verify(sg, m, n, pk) == 0)
			bad++;
	}
	bad += selftest_public();
	return bad;
}

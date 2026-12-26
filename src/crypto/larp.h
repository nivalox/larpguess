/*
 * --larponly payloads: a format only LarpGuess understands.
 *
 * The passphrase is stretched into (a) the string used to place the bits, so
 * OutGuess with the same passphrase looks in the wrong places, and (b) keys
 * that encrypt and authenticate the payload: salt | ciphertext | tag.
 */
#ifndef LG_LARP_H
#define LG_LARP_H

#include <stddef.h>

#define LGO_SALTLEN	16
#define LGO_TAGLEN	32
#define LGO_OVERHEAD	(LGO_SALTLEN + LGO_TAGLEN)

typedef struct {
	char place[65];			/* stego key for bit placement */
	unsigned char enc[64], mac[64];
} lgo_keys;

void lgo_derive(const char *pass, lgo_keys *k);

/* Clears key material. */
void lgo_wipe(lgo_keys *k);

/* Caller frees. NULL on error (with *err set to a static string). */
unsigned char *lgo_seal(const lgo_keys *k, const unsigned char *msg,
    size_t len, size_t *outlen, const char **err);

/* --strong: salt | ChaCha20-Poly1305 ciphertext | tag, keyed with Argon2id
 * (3 passes over 64 MiB). Only LarpGuess 0.7.0 and later can read it. */
unsigned char *lgo_seal_strong(const lgo_keys *k, const unsigned char *msg,
    size_t len, size_t *outlen, const char **err);

/* Decrypts data in place; the message is moved to its start.
 * Returns 0, or -1 if this is not an intact payload for these keys. */
int lgo_open(const lgo_keys *k, unsigned char *data, size_t len,
    size_t *msglen);

#endif

/*
 * Self-contained Ed25519 (RFC 8032) and SHA-512, no external dependencies.
 * Based on the public domain TweetNaCl design (compact, constant-time-ish
 * field arithmetic); written for LarpGuess so it builds unchanged on
 * Windows, Linux and Termux.
 */
#ifndef LG_ED25519_H
#define LG_ED25519_H

#include <stddef.h>

#define ED_SEEDLEN	32
#define ED_PUBLEN	32
#define ED_SIGLEN	64

void lg_sha512(unsigned char out[64], const unsigned char *m, size_t n);
/* public key from a 32 byte seed */
void lg_ed25519_pubkey(unsigned char pk[ED_PUBLEN],
    const unsigned char seed[ED_SEEDLEN]);
void lg_ed25519_sign(unsigned char sig[ED_SIGLEN], const unsigned char *m,
    size_t n, const unsigned char seed[ED_SEEDLEN]);
/* returns 0 when the signature is valid, -1 otherwise */
int  lg_ed25519_verify(const unsigned char sig[ED_SIGLEN],
    const unsigned char *m, size_t n, const unsigned char pk[ED_PUBLEN]);

#endif

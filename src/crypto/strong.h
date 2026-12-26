/*
 * Primitives for the --strong payload format: Argon2id (RFC 9106, one lane)
 * and ChaCha20-Poly1305 (RFC 8439). Checked against an independent
 * implementation; lg_strong_selftest() holds known answers.
 */
#ifndef LG_STRONG_H
#define LG_STRONG_H

#include <stddef.h>

/* 0 on success, -1 if the memory can't be had. m_kib >= 8, t >= 1 */
int lg_argon2id(unsigned char *out, size_t outlen, const void *pw,
    size_t pwlen, const void *salt, size_t saltlen, unsigned t,
    unsigned m_kib);

/* encrypt buf in place and write the 16-byte tag */
void lg_aead_seal(const unsigned char key[32], const unsigned char nonce[12],
    const void *aad, size_t aadlen, unsigned char *buf, size_t len,
    unsigned char tag[16]);

/* 0 and buf decrypted, or -1 and buf untouched */
int lg_aead_open(const unsigned char key[32], const unsigned char nonce[12],
    const void *aad, size_t aadlen, unsigned char *buf, size_t len,
    const unsigned char tag[16]);

/* 0 if both primitives give their known answers */
int lg_strong_selftest(void);

#endif

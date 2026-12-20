/*
 * Hidden stamps and Ed25519 signatures for the hidden message.
 *
 * The stamp/signature is a small trailer appended to the message *before*
 * it is hidden, so it travels inside the same encrypted, key-scattered bit
 * stream and is only readable with the key. Messages hidden without
 * --signature/--sign carry no trailer and are byte-identical to before.
 */
#ifndef LG_SIG_H
#define LG_SIG_H

#include <stddef.h>
#include "ed25519.h"

#define LGS_DEFAULT_STAMP	"larpguess"
#define LGS_MAXSTAMP		200
#define LGS_MAXTOTAL		65535	/* the hidden payload length is 16 bit */

typedef struct {
	size_t msglen;			/* message bytes in front of the trailer */
	char stamp[LGS_MAXSTAMP + 1];
	int  has_stamp;
	int  has_sig;
	unsigned char pub[ED_PUBLEN];
	unsigned char sig[ED_SIGLEN];
	int  valid;			/* signature checks out against .pub */
} lgs_info;

/* key files: <base>.key (secret) and <base>.pub (public). 0 = ok */
int  lgs_keygen(const char *base, char *fp, size_t fplen);
int  lgs_load_secret(const char *path, unsigned char seed[ED_SEEDLEN]);
int  lgs_load_public(const char *path, unsigned char pub[ED_PUBLEN]);
void lgs_fingerprint(const unsigned char pub[ED_PUBLEN], char *out, size_t n);

/* message + trailer. stamp and/or seed may be NULL. Caller frees. NULL on
 * error (with *err set to a static string). */
unsigned char *lgs_build(const unsigned char *msg, size_t mlen,
    const char *stamp, const unsigned char *seed, size_t *outlen,
    const char **err);

/* Look for a trailer. Returns 1 when one is present (info filled in,
 * verification done), 0 when the data has none. */
int  lgs_parse(const unsigned char *data, size_t len, lgs_info *info);

/* SHA-512 + RFC 8032 known-answer tests; returns the number of failures */
int  lgs_selftest(void);

#endif

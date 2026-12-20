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

/*
 * Public payloads (--public). The message is hidden as plain text: no
 * passphrase, no encryption. Bits are scattered with the fixed, published
 * key below, so anybody can find and read them; it is not a secret. The
 * payload is framed as "LGP1" + payload + CRC-32 so that a reader can tell a
 * public payload from noise (or from an encrypted one) and reject damaged
 * ones. The CRC only detects accidents; authenticity comes from the Ed25519
 * signature inside the payload, checked against a trusted public key.
 */
#define LGS_PUBLIC_KEY		"larpguess-public-payload-v1"
#define LGS_PUB_OVERHEAD	8	/* magic + CRC-32 */

enum {
	LGP_OK = 0,		/* framed and intact */
	LGP_NOT_PUBLIC,		/* no "LGP1" frame: not a public payload */
	LGP_DAMAGED		/* frame present but truncated or CRC mismatch */
};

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

/* Frame a payload (message + optional trailer) as a public payload. Caller
 * frees. NULL on error (with *err set to a static string). */
unsigned char *lgs_pub_wrap(const unsigned char *payload, size_t len,
    size_t *outlen, const char **err);

/* Check and strip the public frame. On LGP_OK, *inner points into data and
 * *innerlen is its length (no copy is made). */
int  lgs_pub_unwrap(const unsigned char *data, size_t len,
    const unsigned char **inner, size_t *innerlen);

/* Look for a trailer. Returns 1 when one is present (info filled in,
 * verification done), 0 when the data has none. */
int  lgs_parse(const unsigned char *data, size_t len, lgs_info *info);

/* SHA-512 + RFC 8032 known-answer tests; returns the number of failures */
int  lgs_selftest(void);

#endif

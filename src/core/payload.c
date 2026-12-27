/*
 * Larpguess - Universal Steganograpy Tool
 *
 * Copyright 1999-2001 Niels Provos <provos@citi.umich.edu>
 * Copyright 2002      Samuele Giovanni Tonon <samu@debian.org>
 * Copyright 2016      Joao Eriberto Mota Filho <eriberto@debian.org>
 * Copyright 2017      Chris Rorvick <chris@rorvick.com>
 * Copyright 2020      Robin Vobruba <hoijui.quaero@gmail.com>
 * Copyright 2021      Daniel T. Borelli <daltomi@disroot.org>
 * Features
 * - preserves frequency count based statistics
 * - multiple data embedding
 * - PRNG driven selection of bits
 * - error correcting encoding
 * - modular architecture for different selection and embedding algorithms
 */

/*
 * Copyright 1999-2001 Niels Provos <provos@citi.umich.edu>
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. All advertising materials mentioning features or use of this software
 *    must display the following acknowledgement:
 *      This product includes software developed by Niels Provos.
 * 4. The name of the author may not be used to endorse or promote products
 *    derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
 * OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
 * NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "app.h"

/* the stamp comes from the image: keep terminal control sequences out */
static const char *
printable_stamp(const char *s)
{
	static char out[LGS_MAXSTAMP + 1];
	size_t i;

	for (i = 0; s[i] != '\0' && i < LGS_MAXSTAMP; i++) {
		unsigned char c = s[i];

		if (c < 32 || c == 127 ||
		    (c == 0xc2 && (unsigned char)s[i + 1] >= 0x80 &&
		    (unsigned char)s[i + 1] < 0xa0))
			c = '?';
		out[i] = c;
	}
	out[i] = '\0';
	return out;
}

/* Print a short, safe preview of extracted bytes. Returns 1 when the data
 * looks like text (>= 90% printable), 0 for binary. */
int
print_preview(FILE *f, FILE *tmp, long size)
{
	char buf[61];
	size_t n, i, good = 0;
	int text;

	rewind(tmp);
	n = fread(buf, 1, sizeof(buf) - 1, tmp);
	for (i = 0; i < n; i++) {
		unsigned char c = buf[i];

		if (c == '\n' || c == '\r' || c == '\t') {
			buf[i] = ' ';
			good++;
		} else if (c >= 32 && c <= 126)
			good++;
		else
			buf[i] = '?';
	}
	buf[n] = '\0';
	text = n > 0 && good * 10 >= n * 9;
	if (text)
		ui_print(f, "    {dim}text:{/} \"%s\"%s\n", buf,
		    size > (long)n ? "..." : "");
	else
		ui_print(f, "    {dim}binary data, %ld bytes - may be a false positive "
		    "(wrong key?){/}\n", size);
	return text;
}

/*
 * Look for a --larponly payload made with this passphrase. Silent and safe on
 * any image, like public_retrieve(). Returns 0 and sets *out on success.
 */
int
larp_retrieve(bitmap *bm, int flags, const char *pass, u_char **out,
    int *outlen)
{
	iterator liter;
	struct arc4_stream las, ltas;
	lgo_keys k;
	u_char *enc, *dec;
	size_t mlen;
	int len;

	flags |= STEG_PROBE;
	lgo_derive(pass, &k);
	arc4_initkey(&las, "Encryption", k.place, strlen(k.place));
	ltas = las;
	iterator_init(&liter, bm, k.place, strlen(k.place));

	enc = steg_retrieve(&len, bm, &liter, &las, flags);
	if (enc == NULL)
		return -1;
	dec = decode_data(enc, &len, &ltas, flags);
	free(enc);
	if (len <= 0 || lgo_open(&k, dec, (size_t)len, &mlen) != 0) {
		lgo_wipe(&k);
		free(dec);
		return -1;
	}
	lgo_wipe(&k);
	*out = dec;
	*outlen = (int)mlen;
	return 0;
}

/*
 * Look for a public (--public) payload: plain text, located with the fixed
 * key LGS_PUBLIC_KEY, framed and checksummed. Nothing is printed and nothing
 * can exit, so it is safe to call on any image to see whether it holds one.
 * Returns LGP_OK (*out = malloc'd payload without the frame, *outlen its
 * size), LGP_NOT_PUBLIC (nothing public here) or LGP_DAMAGED (a public frame
 * was found but it is truncated or fails its checksum).
 */
int
public_retrieve(bitmap *bm, int flags, u_char **out, int *outlen)
{
	iterator piter;
	struct arc4_stream pas, ptas;
	const unsigned char *inner;
	size_t ilen;
	u_char *enc, *dec;
	int len, rc;

	flags |= STEG_PUBLIC | STEG_PROBE;
	arc4_initkey(&pas, "Encryption", LGS_PUBLIC_KEY, strlen(LGS_PUBLIC_KEY));
	ptas = pas;
	iterator_init(&piter, bm, LGS_PUBLIC_KEY, strlen(LGS_PUBLIC_KEY));

	enc = steg_retrieve(&len, bm, &piter, &pas, flags);
	if (enc == NULL)
		return LGP_NOT_PUBLIC;
	dec = decode_data(enc, &len, &ptas, flags);
	free(enc);
	if (len <= 0) {
		free(dec);
		return LGP_NOT_PUBLIC;
	}
	rc = lgs_pub_unwrap(dec, (size_t)len, &inner, &ilen);
	if (rc != LGP_OK) {
		free(dec);
		return rc;
	}
	memmove(dec, inner, ilen);
	*out = dec;
	*outlen = (int)ilen;
	return LGP_OK;
}

/* report stamp and signature, and cut the trailer off the message */
void
check_trailer(const u_char *data, int *datalen, const char *verify_path,
    int public_ok)
{
	lgs_info si;
	int signed_ = lgs_parse(data, (size_t)*datalen, &si);
	unsigned char want[ED_PUBLEN];
	char fp[32];

	if (verify_path != NULL) {
		int rc = lgs_load_public(verify_path, want);

		if (rc != 0) {
			ui_err(rc == -1 ? "can't open key file '%s': %s\n"
			    : "'%s' is not a LarpGuess public key%s\n",
			    verify_path, rc == -1 ? strerror(errno) : "");
			exit(1);
		}
	}
	if (public_ok)
		ui_print(stderr, "{cyn}Payload:{/} {yel}public{/} - plain text, "
		    "no passphrase%s\n", signed_ && si.has_sig ? "" :
		    " {dim}(unsigned: nobody vouches for the content){/}");
	if (signed_ && si.has_stamp)
		ui_print(stderr, "{cyn}Stamp:{/} %s\n", printable_stamp(si.stamp));
	if (signed_ && si.has_sig) {
		lgs_fingerprint(si.pub, fp, sizeof(fp));
		if (!si.valid) {
			ui_err("BAD signature (key %s): the message was altered "
			    "or the signature is forged\n", fp);
			exit(3);
		}
		if (verify_path != NULL && memcmp(si.pub, want, ED_PUBLEN) != 0) {
			ui_err("valid signature, but by key %s which is not %s\n",
			    fp, verify_path);
			exit(3);
		}
		if (verify_path != NULL)
			ui_print(stderr, "{grn}{b}Signature valid{/} - signed by %s "
			    "{dim}(matches %s){/}\n", fp, verify_path);
		else if (public_ok)
			/* anybody can write a public payload with a key of their own */
			ui_print(stderr, "{yel}Signature consistent{/} with the key inside "
			    "the image (%s), {b}author NOT verified{/}: that key proves "
			    "nothing about who signed. Use --verify <pub file>\n", fp);
		else
			ui_print(stderr, "{grn}Signature valid{/} - signed by key %s "
			    "{dim}(embedded key; use --verify <pub file> to pin the signer){/}\n", fp);
	} else if (verify_path != NULL) {
		ui_err("no signature found in the message\n");
		exit(3);
	}
	if (signed_)
		*datalen = (int)si.msglen;
}

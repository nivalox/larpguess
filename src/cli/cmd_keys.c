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
#include "release_key.h"

/* the key commands; each one exits */

void
cmd_selftest(void)
{
	int bad = lgs_selftest();

	if (!bad && lg_strong_selftest() != 0)
		bad = -2;
	if (bad) {
		ui_err("crypto self-test FAILED (%d)\n", bad);
		exit(1);
	}
	ui_print(stdout, "{grn}crypto self-test passed{/} {dim}(SHA-512, Ed25519, Argon2id, ChaCha20-Poly1305){/}\n");
	exit(0);
}

void
cmd_fingerprint(const char *progname, int argc, char **argv)
{
	unsigned char pub[ED_PUBLEN];
	char fp[128];

	if (argc != 2 || lgs_load_public(argv[1], pub) != 0) {
		ui_err("usage: %s fingerprint <key.pub> (a LarpGuess "
		    "public key file)\n", progname);
		exit(1);
	}
	lgs_fingerprint(pub, fp, sizeof(fp));
	printf("%s\n", fp);
	exit(0);
}

void
cmd_keygen(const char *keygen_name)
{
	char fp[32];

	if (lgs_keygen(keygen_name, fp, sizeof(fp)) != 0) {
		ui_err("can't create the key pair '%s': %s\n", keygen_name,
		    strerror(errno));
		exit(1);
	}
	ui_print(stdout, "{grn}{b}created{/} %s.key {dim}(secret - keep it private){/}\n"
	    "        %s.pub {dim}(public - share it){/}\n"
	    "{b}fingerprint{/} %s\n", keygen_name, keygen_name, fp);
	exit(0);
}

#define FILE_LABEL	"larpguess-file-v1"	/* keeps these apart from other uses of a key */
#define FILE_MAX	(256L * 1024 * 1024)

/* what is signed for a file: the label and the SHA-512 of its contents */
static int
file_digest(const char *path, unsigned char out[sizeof(FILE_LABEL) + 64])
{
	FILE *f = fopen(path, "rb");
	unsigned char *buf = NULL, *more;
	size_t len = 0, cap = 0, n;

	if (f == NULL)
		return -1;
	do {
		if (len == cap) {
			cap = cap ? cap * 2 : 65536;
			more = cap <= FILE_MAX ? realloc(buf, cap) : NULL;
			if (more == NULL) {
				free(buf);
				fclose(f);
				return -1;
			}
			buf = more;
		}
		n = fread(buf + len, 1, cap - len, f);
		len += n;
	} while (n > 0);
	n = ferror(f);
	fclose(f);
	if (n) {
		free(buf);
		return -1;
	}
	memcpy(out, FILE_LABEL, sizeof(FILE_LABEL));
	lg_sha512(out + sizeof(FILE_LABEL), buf, len);
	free(buf);
	return 0;
}

/* 0 when sigfile is pub's signature over path, -1 for anything else */
int
verify_file(const char *path, const char *sigfile,
    const unsigned char pub[ED_PUBLEN])
{
	unsigned char msg[sizeof(FILE_LABEL) + 64], sig[ED_SIGLEN];
	FILE *f = fopen(sigfile, "r");
	int i, ok = f != NULL;
	unsigned v;

	for (i = 0; ok && i < ED_SIGLEN; i++) {
		ok = fscanf(f, "%2x", &v) == 1;
		sig[i] = (unsigned char)v;
	}
	if (f != NULL)
		fclose(f);
	if (!ok || file_digest(path, msg) != 0)
		return -1;
	return lg_ed25519_verify(sig, msg, sizeof(msg), pub);
}

/* the key built into this program; 0 when there is one */
int
release_key(unsigned char pub[ED_PUBLEN])
{
	const char *hex = LARP_RELEASE_KEY;
	unsigned v;
	int i;

	if (strlen(hex) != 2 * ED_PUBLEN ||
	    strspn(hex, "0123456789abcdefABCDEF") != 2 * ED_PUBLEN)
		return -1;
	for (i = 0; i < ED_PUBLEN; i++) {
		if (sscanf(hex + 2 * i, "%2x", &v) != 1)
			return -1;
		pub[i] = (unsigned char)v;
	}
	return 0;
}

void
cmd_sign_file(const char *progname, int argc, char **argv)
{
	unsigned char msg[sizeof(FILE_LABEL) + 64], sig[ED_SIGLEN];
	unsigned char seed[ED_SEEDLEN];
	char out[1100];
	FILE *f;
	int i;

	if (argc != 3) {
		ui_err("usage: %s sign <file> <secret.key>\n", progname);
		exit(1);
	}
	if (lgs_load_secret(argv[2], seed) != 0) {
		ui_err("'%s' is not a LarpGuess secret key\n", argv[2]);
		exit(1);
	}
	if (file_digest(argv[1], msg) != 0 ||
	    snprintf(out, sizeof(out), "%s.sig", argv[1]) >= (int)sizeof(out)) {
		ui_err("can't read '%s'\n", argv[1]);
		exit(1);
	}
	lg_ed25519_sign(sig, msg, sizeof(msg), seed);
	memset(seed, 0, sizeof(seed));
	f = fopen(out, "w");
	for (i = 0; f != NULL && i < ED_SIGLEN; i++)
		fprintf(f, "%02x", sig[i]);
	if (f == NULL || fputc('\n', f) == EOF || fclose(f) != 0) {
		ui_err("can't write '%s'\n", out);
		exit(1);
	}
	ui_print(stdout, "{grn}signed:{/} %s\n", out);
	exit(0);
}

void
cmd_verify_file(const char *progname, int argc, char **argv)
{
	unsigned char pub[ED_PUBLEN];
	char sigfile[1100];

	if (argc != 2 && argc != 3) {
		ui_err("usage: %s verify <file> [key.pub]\n", progname);
		exit(1);
	}
	if (argc == 3 ? lgs_load_public(argv[2], pub) != 0 :
	    release_key(pub) != 0) {
		ui_err(argc == 3 ? "not a LarpGuess public key file\n" :
		    "this copy has no release key; name a .pub file\n");
		exit(1);
	}
	snprintf(sigfile, sizeof(sigfile), "%s.sig", argv[1]);
	if (verify_file(argv[1], sigfile, pub) != 0) {
		ui_err("BAD or missing signature: do not trust '%s'\n", argv[1]);
		exit(3);
	}
	ui_print(stdout, "{grn}good signature:{/} %s\n", argv[1]);
	exit(0);
}

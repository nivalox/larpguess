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

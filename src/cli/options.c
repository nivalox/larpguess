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

/* set by `scan` for the copy of ourselves that examines one image */

const struct option longopts[] = {
	{ "help",       no_argument,       NULL, 'h' },
	{ "version",    no_argument,       NULL, 'V' },
	{ "menu",       no_argument,       NULL, 'M' },
	{ "color",      optional_argument, NULL, OPT_COLOR },
	{ "no-color",   no_argument,       NULL, OPT_NOCOLOR },
	{ "data",       required_argument, NULL, 'd' },
	{ "data2",      required_argument, NULL, 'D' },
	{ "retrieve",   no_argument,       NULL, 'r' },
	{ "extract",    no_argument,       NULL, 'r' },
	{ "key",        required_argument, NULL, 'k' },
	{ "key2",       required_argument, NULL, 'K' },
	{ "ecc",        no_argument,       NULL, 'e' },
	{ "ecc2",       no_argument,       NULL, 'E' },
	{ "start",      required_argument, NULL, 's' },
	{ "start2",     required_argument, NULL, 'S' },
	{ "iterations", required_argument, NULL, 'i' },
	{ "iterations2",required_argument, NULL, 'I' },
	{ "param",      required_argument, NULL, 'p' },
	{ "derive",     required_argument, NULL, 'x' },
	{ "mark",       no_argument,       NULL, 'm' },
	{ "stats",      no_argument,       NULL, 't' },
	{ "no-foil",    no_argument,       NULL, OPT_NOFOIL },
	{ "signature",  optional_argument, NULL, OPT_SIGNATURE },
	{ "sign",       required_argument, NULL, OPT_SIGN },
	{ "verify",     required_argument, NULL, OPT_VERIFY },
	{ "keygen",     required_argument, NULL, OPT_KEYGEN },
	{ "public",     no_argument,       NULL, OPT_PUBLIC },
	{ "larponly",   no_argument,       NULL, OPT_LARPONLY },
	{ "lo",         no_argument,       NULL, OPT_LARPONLY },
	{ "fourier",    no_argument,       NULL, 'f' },
	/* short long forms */
	{ "hp", no_argument, NULL, 'h' },
	{ "ver", no_argument, NULL, 'V' },
	{ "ui", no_argument, NULL, 'M' },
	{ "clr", optional_argument, NULL, OPT_COLOR },
	{ "nc", no_argument, NULL, OPT_NOCOLOR },
	{ "dat", required_argument, NULL, 'd' },
	{ "dat2", required_argument, NULL, 'D' },
	{ "ret", no_argument, NULL, 'r' },
	{ "pw", required_argument, NULL, 'k' },
	{ "pw2", required_argument, NULL, 'K' },
	{ "fix", no_argument, NULL, 'e' },
	{ "fix2", no_argument, NULL, 'E' },
	{ "st", required_argument, NULL, 's' },
	{ "st2", required_argument, NULL, 'S' },
	{ "it", required_argument, NULL, 'i' },
	{ "it2", required_argument, NULL, 'I' },
	{ "qual", required_argument, NULL, 'p' },
	{ "dx", required_argument, NULL, 'x' },
	{ "mk", no_argument, NULL, 'm' },
	{ "stat", no_argument, NULL, 't' },
	{ "nf", no_argument, NULL, OPT_NOFOIL },
	{ "sg", optional_argument, NULL, OPT_SIGNATURE },
	{ "sn", required_argument, NULL, OPT_SIGN },
	{ "vf", required_argument, NULL, OPT_VERIFY },
	{ "kg", required_argument, NULL, OPT_KEYGEN },
	{ "pub", no_argument, NULL, OPT_PUBLIC },
	{ "ft", no_argument, NULL, 'f' },
	/* cleaning, dry runs and wiping */
	{ "clean",   no_argument, NULL, OPT_CLEAN },
	{ "cln",     no_argument, NULL, OPT_CLEAN },
	{ "output",  required_argument, NULL, 'o' },
	{ "out",     required_argument, NULL, 'o' },
	{ "dry-run", no_argument, NULL, OPT_DRYRUN },
	{ "dr",      no_argument, NULL, OPT_DRYRUN },
	{ "yes",     no_argument, NULL, OPT_YES },
	{ "source",  no_argument, NULL, OPT_SOURCE },
	{ "src",     no_argument, NULL, OPT_SOURCE },
	{ "classic", no_argument, NULL, OPT_CLASSIC },
	{ "csc",     no_argument, NULL, OPT_CLASSIC },
	{ "strong",  no_argument, NULL, OPT_STRONG },
	{ "stg",     no_argument, NULL, OPT_STRONG },
	{ "wipe",    no_argument, NULL, OPT_WIPE },
	{ "wp",      no_argument, NULL, OPT_WIPE },
	{ NULL, 0, NULL, 0 }
};

int
parse_verb(const char *w)
{
	static const struct { const char *word; int verb; } tab[] = {
		{ "hide", VERB_HIDE },  { "embed", VERB_HIDE },
		{ "write", VERB_HIDE }, { "encode", VERB_HIDE },
		{ "read", VERB_READ },  { "extract", VERB_READ },
		{ "reveal", VERB_READ },{ "decode", VERB_READ },
		{ "show", VERB_READ },
		{ "scan", VERB_SCAN },  { "check", VERB_SCAN },
		{ "probe", VERB_SCAN }, { "detect", VERB_SCAN },
		{ "help", VERB_HELP },  { "version", VERB_VERSION },
		{ "menu", VERB_MENU },
		{ "keygen", VERB_KEYGEN },
		{ "selftest", VERB_SELFTEST },
		{ "info", VERB_INFO },  { "clean", VERB_CLEAN },
		{ "fingerprint", VERB_FINGERPRINT }, { "fp", VERB_FINGERPRINT },
		{ "update", VERB_UPDATE },          { "up", VERB_UPDATE },
		{ "sign", VERB_SIGN },              { "verify", VERB_VERIFY },
		/* short forms */
		{ "i", VERB_INFO },     { "cl", VERB_CLEAN },
		{ "h", VERB_HIDE },     { "r", VERB_READ },
		{ "s", VERB_SCAN },     { "m", VERB_MENU },
		{ "v", VERB_VERSION },  { "hp", VERB_HELP },
		{ "kg", VERB_KEYGEN },  { "st", VERB_SELFTEST },
	};
	size_t i;

	for (i = 0; i < sizeof(tab) / sizeof(tab[0]); i++)
		if (!strcmp(w, tab[i].word))
			return tab[i].verb;
	return VERB_NONE;
}

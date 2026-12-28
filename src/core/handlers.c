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

/* format handlers */

handler *handlers[] = {
	&pnm_handler,
	&jpg_handler,
	&png_handler
};

/* Last resort when the extension is missing or unknown (.jpe, .jfif, no
 * extension, ...): look at the first bytes of an existing file. */
static handler *
sniff_handler(const char *path)
{
	unsigned char m[8];
	size_t n;
	FILE *f = fopen(path, "rb");

	if (f == NULL)
		return NULL;
	n = fread(m, 1, sizeof(m), f);
	fclose(f);
	if (n >= 3 && m[0] == 0xFF && m[1] == 0xD8 && m[2] == 0xFF)
		return &jpg_handler;
	if (n == 8 && memcmp(m, PNG_SIGNATURE, 8) == 0)
		return &png_handler;
	if (n >= 2 && m[0] == 'P' && m[1] >= '4' && m[1] <= '6')
		return &pnm_handler;
	return NULL;
}

handler *
get_handler(char *path)
{
	int i;
	char *name;

	if ((name = strrchr(path, '.')) != NULL) {
		name++;
		for (i = sizeof(handlers)/sizeof(handler *) - 1; i >= 0; i--) {
			if (!strcasecmp(name, handlers[i]->extension))
				return handlers[i];
			else if (handlers[i]->extension_alternative)
				if (!strcasecmp(name, handlers[i]->extension_alternative))
					return handlers[i];
		}
	}

	return sniff_handler(path);
}

/* ---- --clean, info, --dry-run, --wipe and `-` (stdin) ------------------- */

const char *
handler_name(const handler *h)
{
	if (h == &jpg_handler)
		return "JPEG";
	if (h == &png_handler)
		return "PNG";
	return "PNM/PPM";
}

/* A cover we can't use: say what works, and why this one doesn't when we
 * know. Exits. */
void
unsupported_format(const char *path)
{
	const char *e = strrchr(path, '.');
	const char *why = NULL;

	if (e != NULL) {
		e++;
		if (!strcasecmp(e, "webp"))
			why = "WebP needs its own codec, which LarpGuess does not include";
		else if (!strcasecmp(e, "heic") || !strcasecmp(e, "heif") ||
		    !strcasecmp(e, "avif"))
			why = "HEIC, HEIF and AVIF need an HEVC or AV1 codec, which LarpGuess "
			    "does not include";
		else if (!strcasecmp(e, "gif"))
			why = "GIF uses a palette, which can't carry the bits LarpGuess needs";
		else if (!strcasecmp(e, "bmp") || !strcasecmp(e, "tif") ||
		    !strcasecmp(e, "tiff"))
			why = "not supported yet; converting it to PNG first will work";
	}
	if (strcmp(path, "-") == 0) {
		ui_err("'-' is not an image: to read one from standard input, "
		    "leave the name out (PPM and PGM only)\n");
		exit(1);
	}
	ui_err("can't use '%s': unsupported format\n", path);
	if (why != NULL)
		ui_info("%s\n", why);
	ui_info("supported covers: PNG, JPEG, PPM/PNM (images); TXT, MD (text); "
	    "MP3, M4A, MP4, M4V, MOV (audio and video)\n");
	exit(1);
}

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

/* 1 when dotted version a is older than b */
static int
version_older(const char *a, const char *b)
{
	while (*a != '\0' || *b != '\0') {
		char *ea, *eb;
		unsigned long x = strtoul(a, &ea, 10), y = strtoul(b, &eb, 10);

		if (x != y)
			return x < y;
		a = *ea == '.' ? ea + 1 : ea;
		b = *eb == '.' ? eb + 1 : eb;
	}
	return 0;
}

#define VERSION_URL \
    "https://raw.githubusercontent.com/nivalox/larpguess/refs/heads/master/version.txt"
/* release files, made and signed by .github/workflows/release.yml */
#define DOWNLOAD_URL \
    "https://github.com/nivalox/larpguess/releases/latest/download/"
#define RELEASES_URL "https://github.com/nivalox/larpguess/releases"

/* the ready-made build for this system, if the releases have one */
#if defined(__ANDROID__) && defined(__aarch64__)
#define PLATFORM "termux-aarch64"
#elif defined(__linux__) && !defined(__ANDROID__) && defined(__x86_64__)
#define PLATFORM "linux-x86_64"
#elif defined(__linux__) && !defined(__ANDROID__) && defined(__aarch64__)
#define PLATFORM "linux-aarch64"
#endif

/* first line of a small version file, if it is only digits and dots */
static int
read_version(const char *path, char *out, size_t size)
{
	FILE *in = fopen(path, "rb");
	size_t n;

	if (in == NULL)
		return -1;
	n = fread(out, 1, size - 1, in);
	fclose(in);
	while (n > 0 && strchr(" \t\r\n", out[n - 1]) != NULL)
		n--;
	out[n] = '\0';
	/* it may come from the network: nothing else gets through */
	if (n == 0 || out[0] < '0' || out[0] > '9' ||
	    strspn(out, "0123456789.") != n)
		return -1;
	return 0;
}

/* the version on GitHub, fetched with curl */
static int
latest_version(char *out, size_t size, char *seconds)
{
	char path[512];
	char *args[] = { "curl", "-fsSL", "--max-time", seconds,
	    "--max-filesize", "64", "-o", path, VERSION_URL, NULL };
	int rc = -1;

	if (lg_make_temp(path, sizeof(path), "larpguess-ver") != 0)
		return -1;
	if (lg_spawn_wait("curl", args) == 0)
		rc = read_version(path, out, size);
	remove(path);
	return rc;
}

/* The newer version, or NULL when this copy is current, the check fails or
 * LARPGUESS_NO_UPDATE_CHECK is set. Asks GitHub once per run, for at most
 * 2 seconds. */
const char *
newer_version(void)
{
	static char latest[32];
	static int state;		/* 0 not asked, 1 newer, -1 no */
	const char *off = getenv("LARPGUESS_NO_UPDATE_CHECK");

	if (state == 0)
		state = (off == NULL || *off == '\0') &&
		    latest_version(latest, sizeof(latest), "2") == 0 &&
		    version_older(VERSION, latest) ? 1 : -1;
	return state == 1 ? latest : NULL;
}

/* the warning at the top of the help */
void
update_notice(FILE *f)
{
	const char *latest = newer_version();

	if (latest != NULL)
		ui_print(f, "{yel}{b}[!] Your LarpGuess (%s) is outdated: %s is "
		    "available. Run: larp update{/}\n\n", VERSION, latest);
}

#ifndef _WIN32
/* the full path of the running program, links resolved; 0 if unknown */
static int
own_path(char *out, size_t size)
{
	ssize_t n = readlink("/proc/self/exe", out, size - 1);

	if (n <= 0)
		return 0;
	out[n] = '\0';
	return 1;
}

/* The install prefix of the running program ($prefix/bin/larpguess), so the
 * new version lands on top of it. 0 when it runs from somewhere else. */
static int
own_prefix(char *out, size_t size)
{
	char *slash;

	if (!own_path(out, size) || (slash = strrchr(out, '/')) == NULL)
		return 0;
	*slash = '\0';		/* drop the program's name */
	slash = strrchr(out, '/');
	if (slash == NULL || slash == out || strcmp(slash, "/bin") != 0)
		return 0;
	*slash = '\0';
	return 1;
}

static int
run(char *const args[])
{
	return lg_spawn_wait(args[0], args);
}

/* Put a new program at dest: written beside it first and renamed over it, so
 * dest is always a whole program, even while the old one is running. */
static int
replace_program(const char *from, const char *dest)
{
	char tmp[1200], buf[65536];
	FILE *in, *out = NULL;
	size_t n;
	int ok;

	if (snprintf(tmp, sizeof(tmp), "%s.new", dest) >= (int)sizeof(tmp))
		return -1;
	in = fopen(from, "rb");
	if (in != NULL) {
		remove(tmp);
		out = lg_create_private(tmp);
	}
	ok = out != NULL;
	while (ok && (n = fread(buf, 1, sizeof(buf), in)) > 0)
		ok = fwrite(buf, 1, n, out) == n;
	if (in != NULL) {
		ok = ok && !ferror(in);
		fclose(in);
	}
	if (out != NULL && fclose(out) != 0)
		ok = 0;
	ok = ok && chmod(tmp, 0755) == 0 && rename(tmp, dest) == 0;
	if (!ok && out != NULL)
		remove(tmp);
	return ok ? 0 : -1;
}

/* Install the unpacked release in src over the running program and the
 * helpers that sit next to it. NULL, or what went wrong. */
static const char *
install_build(const char *src)
{
	static const char *const extra[] = { "larpguess-histogram",
	    "seek_script" };
	char self[1024], from[1200], dest[1200], *slash;
	char *check[] = { from, "selftest", NULL };
	struct stat st;
	size_t i;

	if (!own_path(self, sizeof(self)))
		return "can't tell where this program is installed";
	snprintf(from, sizeof(from), "%s/larpguess", src);
	if (chmod(from, 0755) != 0 || run(check) != 0)
		return "the new build does not run on this device";
	if (replace_program(from, self) != 0)
		return "can't replace the program (no permission? try sudo)";
	slash = strrchr(self, '/');
	for (i = 0; slash != NULL && i < sizeof(extra) / sizeof(extra[0]); i++) {
		snprintf(from, sizeof(from), "%s/%s", src, extra[i]);
		snprintf(dest, sizeof(dest), "%.*s/%s", (int)(slash - self),
		    self, extra[i]);
		if (stat(dest, &st) == 0 && stat(from, &st) == 0 &&
		    replace_program(from, dest) != 0)
			ui_warn("could not update %s\n", dest);
	}
	return NULL;
}
#endif

/* `larp update`: install the newest release, ready-made or (--source) built
 * here. Nothing is unpacked or run unless the release key signed it, and it
 * asks first unless yes is set. */
void
cmd_update(int yes, int from_source)
{
	char latest[32];
#ifndef _WIN32
	char dir[400], tarball[512], sigfile[520], src[512], setup[600];
	char vfile[600], prefix[1024], fetched[32], question[128];
	char url[256], sigurl[264];
	unsigned char pub[ED_PUBLEN];
	const char *tmp = getenv("TMPDIR");
	const char *asset, *problem;
	int have_prefix = 0;
#endif

	ui_print(stderr, "{dim}checking GitHub...{/}\n");
	if (latest_version(latest, sizeof(latest), "15") != 0) {
		ui_err("could not check for updates: are you online, and is "
		    "curl installed?\n");
		exit(1);
	}
	if (!version_older(VERSION, latest)) {
		ui_print(stdout, "{grn}up to date:{/} you have %s, GitHub has "
		    "%s\n", VERSION, latest);
		exit(0);
	}
#ifdef _WIN32
	ui_print(stdout, "LarpGuess %s is available. Download it from %s\n",
	    latest, RELEASES_URL);
	exit(0);
#else
	if (release_key(pub) != 0) {
		ui_err("this copy was built without a release key, so it can't "
		    "check a download\n");
		ui_info("get LarpGuess %s from %s\n", latest, RELEASES_URL);
		exit(1);
	}
	asset = "larpguess-source.tar.gz";
	if (!from_source) {
#ifdef PLATFORM
		asset = "larpguess-" PLATFORM ".tar.gz";
#else
		ui_err("there is no ready-made build for this system; use: "
		    "larp update --source\n");
		exit(1);
#endif
	}
	snprintf(url, sizeof(url), "%s%s", DOWNLOAD_URL, asset);
	snprintf(sigurl, sizeof(sigurl), "%s.sig", url);
	if (from_source)
		have_prefix = own_prefix(prefix, sizeof(prefix));
	ui_print(stderr, "{b}%s -> %s{/}\nThis downloads %s from the project's "
	    "releases and %s.\n", VERSION, latest, asset, from_source ?
	    "builds and installs it" : "installs it over this copy");
	if (!yes) {
		if (!lg_isatty(STDIN_FILENO)) {
			ui_err("add --yes to update without being asked\n");
			exit(1);
		}
		snprintf(question, sizeof(question), "Update to %s?", latest);
		if (!ui_confirm(question, 0))
			exit(0);
	}

	if (tmp == NULL || *tmp == '\0')
		tmp = "/tmp";
	if (snprintf(dir, sizeof(dir), "%s/larpguess-update-XXXXXX", tmp) >=
	    (int)sizeof(dir) || mkdtemp(dir) == NULL) {
		ui_err("can't create a temporary folder: %s\n",
		    strerror(errno));
		exit(1);
	}
	snprintf(tarball, sizeof(tarball), "%s/download.tar.gz", dir);
	snprintf(sigfile, sizeof(sigfile), "%s.sig", tarball);
	snprintf(src, sizeof(src), "%s/src", dir);
	snprintf(setup, sizeof(setup), "%s/setup.sh", src);
	snprintf(vfile, sizeof(vfile), "%s/version.txt", src);
	{
		char *get[] = { "curl", "-fSL", "--max-time", "300",
		    "--max-filesize", "104857600", "-o", tarball, url, NULL };
		char *getsig[] = { "curl", "-fsSL", "--max-time", "30",
		    "--max-filesize", "1024", "-o", sigfile, sigurl, NULL };
		char *mk[] = { "mkdir", src, NULL };
		char *untar[] = { "tar", "-xzf", tarball, "-C", src,
		    "--strip-components=1", NULL };
		char *rm[] = { "rm", "-rf", dir, NULL };
		char *build[] = { "sh", setup, "-y", "-p", prefix, NULL };

		if (!have_prefix)
			build[3] = NULL;	/* let setup.sh choose */
		if (run(get) != 0 || run(getsig) != 0) {
			run(rm);
			ui_err("the download failed; nothing was changed\n");
			if (!from_source)
				ui_info("if the release has no build for your "
				    "device, try: larp update --source\n");
			exit(1);
		}
		/* before anything in the archive is unpacked or run */
		if (verify_file(tarball, sigfile, pub) != 0) {
			run(rm);
			ui_err("BAD signature on the download: it was not signed "
			    "with the release key. Nothing was changed\n");
			exit(3);
		}
		if (run(mk) != 0 || run(untar) != 0) {
			run(rm);
			ui_err("can't unpack the download; nothing was changed\n");
			exit(1);
		}
		/* an old but signed release must not replace a newer copy */
		if (read_version(vfile, fetched, sizeof(fetched)) != 0 ||
		    !version_older(VERSION, fetched)) {
			run(rm);
			ui_err("the download is not newer than %s; nothing was "
			    "changed (try again later)\n", VERSION);
			exit(1);
		}
		if (from_source) {
			if (run(build) != 0) {
				ui_err("the build or install failed. The source "
				    "and setup.log are in %s\n", src);
				exit(1);
			}
		} else if ((problem = install_build(src)) != NULL) {
			run(rm);
			ui_err("%s; nothing was changed\n", problem);
			ui_info("you can build it here instead: larp update "
			    "--source\n");
			exit(1);
		}
		run(rm);
	}
	ui_print(stdout, "{grn}{b}updated{/} to LarpGuess %s\n", fetched);
	exit(0);
#endif
}

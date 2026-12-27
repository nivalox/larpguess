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

void
mmap_file(char *name, u_char **data, int *size)
{
	u_char *p;
#ifdef HAVE_MMAP
	int fd;
	struct stat fs;

	if ((fd = open(name, O_RDONLY, 0)) == -1) {
		fprintf(stderr, "Can not open %s\n", name);
		exit(1);
	}

	if (fstat(fd, &fs) == -1) {
		perror("fstat");
		exit(1);
	}

	if (fs.st_size > 0x7fffffff) {
		fprintf(stderr, "%s is too large\n", name);
		exit(1);
	}

	/* mmap() rejects a length of 0 */
	p = NULL;
	if (fs.st_size > 0 && (p = mmap(NULL, fs.st_size, PROT_READ, MAP_SHARED,
	    fd, 0)) == MAP_FAILED) {
		perror("mmap");
		exit(1);
	}
	close(fd);

	*data = p;
	*size = fs.st_size;
#else
	/* no mmap (Windows, ...): read the whole file with stdio */
	FILE *f;
	long n;

	if ((f = fopen(name, "rb")) == NULL) {
		fprintf(stderr, "Can not open %s\n", name);
		exit(1);
	}
	if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 0 ||
	    fseek(f, 0, SEEK_SET) != 0) {
		fprintf(stderr, "Can not determine the size of %s\n", name);
		exit(1);
	}
	p = checkedmalloc(n > 0 ? (size_t)n : 1);
	if (fread(p, 1, (size_t)n, f) != (size_t)n) {
		perror("fread");
		exit(1);
	}
	fclose(f);

	*data = p;
	*size = (int)n;
#endif /* HAVE_MMAP */
}

void
munmap_file(u_char *data, int len)
{
#ifdef HAVE_MMAP
	if (len > 0 && munmap(data, len) == -1) {
		perror("munmap");
		exit(1);
	}
#else
	free (data);
#endif /* HAVE_MMAP */
}

/* temp file holding a literal message given to `hide`; removed at exit */
static char tmp_msg_path[512];

/* temp file holding message + stamp/signature trailer */
char tmp_sig_path[512];

/* temp file holding the public-framed payload (--public) */
char tmp_pub_path[512];

/* output file to remove again if the run fails half way */
char *cleanup_path;

/* only ever delete ordinary files: never a device, pipe or directory */
static void
remove_regular(const char *path)
{
	struct stat st;

	if (stat(path, &st) == 0 && (st.st_mode & S_IFMT) == S_IFREG)
		remove(path);
}

/* The output is opened only once there is something to write, so a failed
 * run leaves an existing file alone and the input can be the output. */
FILE *
open_output(char *path)
{
	FILE *f = fopen(path, "wb");

	if (f == NULL) {
		ui_err("Can't open output file '%s': %s\n", path, strerror(errno));
		exit(1);
	}
	cleanup_path = path;	/* removed again if we fail */
	return f;
}

/* a full disk or closed pipe must not look like success */
void
finish_output(FILE *f)
{
	int bad = fflush(f) != 0 || ferror(f);

	if (f != stdout && fclose(f) != 0)
		bad = 1;
	if (bad) {
		ui_err("error while writing the output: %s\n", strerror(errno));
		exit(1);
	}
}

int
same_file(const char *a, const char *b)
{
	struct stat sa, sb;

	if (!strcmp(a, b))
		return 1;
	return stat(a, &sa) == 0 && stat(b, &sb) == 0 && sa.st_ino != 0 &&
	    sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
}

void
at_exit_cleanup(void)
{
	if (tmp_msg_path[0] != '\0')
		remove(tmp_msg_path);
	if (tmp_sig_path[0] != '\0')
		remove(tmp_sig_path);
	if (tmp_pub_path[0] != '\0')
		remove(tmp_pub_path);
	if (cleanup_path != NULL)
		remove_regular(cleanup_path);
}

/* `larpguess hide "some text" cover.jpg` -> use the text itself as message */
char *
literal_message_file(const char *text)
{
	FILE *f;
	size_t len = strlen(text);

	if (lg_make_temp(tmp_msg_path, sizeof(tmp_msg_path), "larpguess-msg") != 0) {
		tmp_msg_path[0] = '\0';
		ui_err("can't create a temporary file for the message: %s\n",
		    strerror(errno));
		exit(1);
	}
	f = fopen(tmp_msg_path, "wb");
	if (f == NULL || fwrite(text, 1, len, f) != len || fclose(f) != 0) {
		ui_err("can't write the temporary message file\n");
		exit(1);
	}
	return tmp_msg_path;
}

/* `-` as the message: copy standard input into a temporary file */
char *
stdin_message(void)
{
	char buf[8192];
	size_t n;
	FILE *f;

	if (lg_isatty(STDIN_FILENO))
		ui_info("reading the message from the terminal; end it with Ctrl-D\n");
	if (lg_make_temp(tmp_msg_path, sizeof(tmp_msg_path), "larpguess-msg") != 0) {
		tmp_msg_path[0] = '\0';
		ui_err("can't create a temporary file for the message: %s\n",
		    strerror(errno));
		exit(1);
	}
	f = fopen(tmp_msg_path, "wb");
	if (f == NULL) {
		ui_err("can't write the temporary message file\n");
		exit(1);
	}
	lg_set_binary(stdin);
	while ((n = fread(buf, 1, sizeof(buf), stdin)) > 0)
		if (fwrite(buf, 1, n, f) != n) {
			ui_err("can't write the temporary message file\n");
			exit(1);
		}
	if (fclose(f) != 0) {
		ui_err("can't write the temporary message file\n");
		exit(1);
	}
	return tmp_msg_path;
}

/* move a finished copy over its target; copy the bytes where rename() won't
 * replace (Windows). The copy is removed only after it is all written. */
void
commit_file(const char *tmp, const char *target)
{
	char buf[8192];
	size_t n;
	FILE *in, *out;
	int bad = 0;

	if (rename(tmp, target) == 0)
		return;
	in = fopen(tmp, "rb");
	out = in != NULL ? fopen(target, "wb") : NULL;
	if (out == NULL) {
		ui_err("can't replace '%s': %s (the cleaned copy is '%s')\n", target,
		    strerror(errno), tmp);
		exit(1);
	}
	while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
		if (fwrite(buf, 1, n, out) != n) {
			bad = 1;
			break;
		}
	if (ferror(in) || fclose(out) != 0)
		bad = 1;
	fclose(in);
	if (bad) {
		ui_err("error while replacing '%s'; the cleaned copy is kept in '%s'\n",
		    target, tmp);
		exit(1);
	}
	remove(tmp);
}

/* 1 for a symbolic link (never on Windows builds) */
int
is_symlink(const char *path)
{
#ifndef _WIN32
	struct stat st;

	return lstat(path, &st) == 0 && S_ISLNK(st.st_mode);
#else
	(void)path;
	return 0;
#endif
}

/* push a file's data to the disk, not just to the OS cache */
int
sync_file(FILE *f)
{
	if (fflush(f) != 0)
		return -1;
#ifdef _WIN32
	return _commit(_fileno(f));
#else
	return fsync(fileno(f));
#endif
}

/* stat a file that --clean or --wipe will destroy data in: it must be a plain
 * file, or we would follow a link or write to a device. Exits otherwise. */
void
plain_file(const char *what, const char *path, struct stat *st)
{
	if (is_symlink(path)) {
		ui_err("%s refused: '%s' is a symbolic link; name the real file\n",
		    what, path);
		exit(1);
	}
	if (stat(path, st) != 0) {
		ui_err("%s: can't open '%s': %s\n", what, path, strerror(errno));
		exit(1);
	}
	if ((st->st_mode & S_IFMT) != S_IFREG) {
		ui_err("%s refused: '%s' is not a regular file\n", what, path);
		exit(1);
	}
}

/* 1 when both files hold the same bytes */
int
files_equal(const char *a, const char *b)
{
	FILE *fa = fopen(a, "rb"), *fb = fopen(b, "rb");
	unsigned char ba[4096], bb[4096];
	int same = 0;

	if (fa != NULL && fb != NULL) {
		for (;;) {
			size_t na = fread(ba, 1, sizeof(ba), fa);
			size_t nb = fread(bb, 1, sizeof(bb), fb);

			if (na != nb || memcmp(ba, bb, na) != 0)
				break;
			if (na == 0) {
				same = 1;
				break;
			}
		}
	}
	if (fa != NULL)
		fclose(fa);
	if (fb != NULL)
		fclose(fb);
	return same;
}

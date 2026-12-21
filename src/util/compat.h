/*
 * compat.h - small portability layer (POSIX <-> native Windows)
 *
 * Everything that differs between Unix and Windows lives behind the lg_*
 * functions declared here; the Windows API is only used in compat.c so that
 * windows.h never meets the libjpeg headers (they both define `boolean`).
 *
 * This file is under the same license as the rest of the project.
 */
#ifndef _LARPGUESS_COMPAT_H
#define _LARPGUESS_COMPAT_H

#include <sys/types.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
/* BSD-style integer names used throughout the code base */
typedef unsigned char	u_char;
typedef unsigned short	u_short;
typedef unsigned int	u_int;
typedef unsigned long	u_long;
typedef uint8_t		u_int8_t;
typedef uint16_t	u_int16_t;
typedef uint32_t	u_int32_t;
typedef uint64_t	u_int64_t;
# ifdef _MSC_VER
typedef intptr_t	ssize_t;
#  define strcasecmp	_stricmp
#  define strncasecmp	_strnicmp
# else
#  include <strings.h>
# endif
# ifndef STDIN_FILENO
#  define STDIN_FILENO	0
#  define STDOUT_FILENO	1
#  define STDERR_FILENO	2
# endif
# define lg_fileno	_fileno
# define lg_dup		_dup
# define lg_fdopen	_fdopen
# define LG_DEVNULL	"NUL"
# define LG_PATH_SEP	'\\'
#else
# include <strings.h>
# include <unistd.h>
# include <netinet/in.h>
# define lg_fileno	fileno
# define lg_dup		dup
# define lg_fdopen	fdopen
# define LG_DEVNULL	"/dev/null"
# define LG_PATH_SEP	'/'
#endif

#if defined(__GNUC__) || defined(__clang__)
# define LG_PRINTF(a, b)	__attribute__((format(printf, a, b)))
#else
# define LG_PRINTF(a, b)
#endif

/* host to network byte order (Windows is always little endian) */
#ifdef _WIN32
static inline uint32_t
lg_htonl(uint32_t v)
{
	return ((v & 0xffu) << 24) | ((v & 0xff00u) << 8) |
	    ((v >> 8) & 0xff00u) | (v >> 24);
}
#else
# define lg_htonl(v)	htonl(v)
#endif

/* One-time terminal setup: ANSI colors and UTF-8 output on Windows. */
void lg_term_init(void);
/* Is this descriptor an interactive terminal (and, for output, one that
 * understands ANSI color sequences)? */
int lg_isatty(int fd);
int lg_tty_color(int fd);
/* Switch a stream to binary mode (a no-op outside Windows). */
void lg_set_binary(FILE *f);

/* Read a line from stdin without echoing it; *echo is handled internally.
 * lg_echo_off() returns 1 when echo was switched off. */
int  lg_echo_off(void);
void lg_echo_restore(void);

/* Last path component; knows about '\\' and "C:" on Windows. */
const char *lg_basename(const char *path);

/* Temporary files */
FILE *lg_tmpfile(void);
int   lg_make_temp(char *path, size_t n, const char *prefix);
int   lg_random(void *buf, size_t n);		/* CSPRNG, 0 = ok */
FILE *lg_create_private(const char *path);	/* new file, 0600, fails if it exists */

/* Environment */
int  lg_setenv(const char *name, const char *value);
void lg_unsetenv(const char *name);

/* Processes: path of the running program (best effort); run a program and
 * wait for it (returns its exit status, -1 on failure); replace the current
 * program (POSIX exec) or run-wait-exit (Windows). Returns only on failure. */
const char *lg_self_path(const char *argv0);
int  lg_spawn_wait(const char *exe, char *const argv[]);
int  lg_exec(const char *exe, char *const argv[]);

#endif /* _LARPGUESS_COMPAT_H */

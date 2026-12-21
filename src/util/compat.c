/*
 * compat.c - small portability layer (POSIX <-> native Windows)
 *
 * This file is under the same license as the rest of the project.
 */
#ifdef _WIN32
# define WIN32_LEAN_AND_MEAN
# define _CRT_SECURE_NO_WARNINGS
# define _CRT_NONSTDC_NO_WARNINGS
# include <windows.h>
# include <io.h>
# include <fcntl.h>
# include <sys/stat.h>
# include <process.h>
#else
# include <signal.h>
# include <sys/wait.h>
# include <fcntl.h>
# include <sys/stat.h>
# include <unistd.h>
# include <termios.h>
#endif

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "compat.h"

const char *
lg_basename(const char *path)
{
	const char *p, *base = path;

	for (p = path; *p; p++) {
		if (*p == '/')
			base = p + 1;
#ifdef _WIN32
		else if (*p == '\\' || (*p == ':' && p == path + 1))
			base = p + 1;
#endif
	}
	return base;
}

#ifdef _WIN32

/* ------------------------------------------------------------------ */
/* Windows                                                              */
/* ------------------------------------------------------------------ */

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
# define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#ifndef ENABLE_PROCESSED_OUTPUT
# define ENABLE_PROCESSED_OUTPUT 0x0001
#endif

static int vt_ok[3];	/* ANSI sequences understood on fd 0..2 */
static int term_done;

static HANDLE
fd_handle(int fd)
{
	intptr_t h = _get_osfhandle(fd);

	return h == -1 ? INVALID_HANDLE_VALUE : (HANDLE)h;
}

void
lg_term_init(void)
{
	int fd;

	if (term_done)
		return;
	term_done = 1;

	for (fd = 1; fd <= 2; fd++) {
		HANDLE h = fd_handle(fd);
		DWORD mode;

		if (h == INVALID_HANDLE_VALUE || !GetConsoleMode(h, &mode))
			continue;
		if (mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING)
			vt_ok[fd] = 1;
		else if (SetConsoleMode(h, mode | ENABLE_PROCESSED_OUTPUT |
		    ENABLE_VIRTUAL_TERMINAL_PROCESSING))
			vt_ok[fd] = 1;
	}
	/* the menu and banners use UTF-8 */
	if (lg_isatty(1) || lg_isatty(2))
		SetConsoleOutputCP(CP_UTF8);
}

int
lg_isatty(int fd)
{
	HANDLE h = fd_handle(fd);
	DWORD mode;

	return h != INVALID_HANDLE_VALUE && GetConsoleMode(h, &mode) != 0;
}

int
lg_tty_color(int fd)
{
	lg_term_init();
	return fd >= 0 && fd <= 2 && lg_isatty(fd) && vt_ok[fd];
}

void
lg_set_binary(FILE *f)
{
	if (f != stdin)		/* nothing to flush on input */
		fflush(f);
	if (_setmode(_fileno(f), _O_BINARY) == -1)
		fprintf(stderr, "warning: could not switch to binary mode\n");
}

static DWORD saved_in_mode;
static int echo_is_off;

int
lg_echo_off(void)
{
	HANDLE h = fd_handle(0);

	if (h == INVALID_HANDLE_VALUE || !GetConsoleMode(h, &saved_in_mode))
		return 0;
	if (!SetConsoleMode(h, saved_in_mode & ~(DWORD)ENABLE_ECHO_INPUT))
		return 0;
	echo_is_off = 1;
	return 1;
}

void
lg_echo_restore(void)
{
	if (echo_is_off) {
		SetConsoleMode(fd_handle(0), saved_in_mode);
		echo_is_off = 0;
	}
}

FILE *
lg_tmpfile(void)
{
	char dir[MAX_PATH], name[MAX_PATH];

	/* tmpfile() would try to create the file in the root of C:\ on
	 * older C runtimes, which fails without administrator rights */
	if (!GetTempPathA(sizeof(dir), dir) ||
	    !GetTempFileNameA(dir, "lgt", 0, name))
		return NULL;
	return fopen(name, "w+bD");	/* D: deleted when closed */
}

int
lg_make_temp(char *path, size_t n, const char *prefix)
{
	char dir[MAX_PATH], name[MAX_PATH];
	char pre[4] = "lgm";

	(void)prefix;
	if (!GetTempPathA(sizeof(dir), dir) ||
	    !GetTempFileNameA(dir, pre, 0, name))	/* creates the file */
		return -1;
	if (strlen(name) >= n)
		return -1;
	strcpy(path, name);
	return 0;
}

int
lg_setenv(const char *name, const char *value)
{
	return _putenv_s(name, value);
}

void
lg_unsetenv(const char *name)
{
	_putenv_s(name, "");	/* an empty value removes the variable */
}

const char *
lg_self_path(const char *argv0)
{
	static char path[MAX_PATH];
	DWORD n = GetModuleFileNameA(NULL, path, sizeof(path));

	if (n == 0 || n >= sizeof(path))
		return argv0;
	return path;
}

/* Quote one argument following the rules of the Microsoft C runtime, which
 * _spawnv does not apply by itself. */
static char *
quote_arg(const char *a)
{
	size_t len = strlen(a), i, bs;
	char *q, *p;
	int need = (len == 0);

	for (i = 0; i < len; i++)
		if (a[i] == ' ' || a[i] == '\t' || a[i] == '"')
			need = 1;
	q = malloc(len * 2 + 3);
	if (q == NULL)
		return NULL;
	if (!need) {
		strcpy(q, a);
		return q;
	}
	p = q;
	*p++ = '"';
	for (i = 0, bs = 0; i < len; i++) {
		if (a[i] == '\\') {
			bs++;
			*p++ = '\\';
		} else if (a[i] == '"') {
			while (bs--)
				*p++ = '\\';	/* double the backslashes */
			*p++ = '\\';
			*p++ = '"';
			bs = 0;
		} else {
			bs = 0;
			*p++ = a[i];
		}
	}
	while (bs--)
		*p++ = '\\';
	*p++ = '"';
	*p = '\0';
	return q;
}

int
lg_spawn_wait(const char *exe, char *const argv[])
{
	size_t n, i;
	char **q;
	intptr_t r;

	for (n = 0; argv[n] != NULL; n++)
		;
	q = calloc(n + 1, sizeof(*q));
	if (q == NULL)
		return -1;
	for (i = 0; i < n; i++)
		if ((q[i] = quote_arg(argv[i])) == NULL) {
			r = -1;
			goto out;
		}
	fflush(NULL);
	r = _spawnv(_P_WAIT, exe, (const char *const *)q);
 out:
	for (i = 0; i < n; i++)
		free(q[i]);
	free(q);
	return (int)r;
}

int
lg_exec(const char *exe, char *const argv[])
{
	/* _execv would return to the prompt before the child is done */
	int r = lg_spawn_wait(exe, argv);

	if (r < 0)
		return -1;
	exit(r);
}


/* ---- secure random bytes / private key files ---- */
#ifdef _MSC_VER
# pragma comment(lib, "advapi32.lib")
#endif
BOOLEAN NTAPI SystemFunction036(PVOID buf, ULONG len);	/* RtlGenRandom */

int
lg_random(void *buf, size_t n)
{
	return SystemFunction036(buf, (ULONG)n) ? 0 : -1;
}

FILE *
lg_create_private(const char *path)
{
	int fd = _open(path, _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY,
	    _S_IREAD | _S_IWRITE);

	return fd < 0 ? NULL : _fdopen(fd, "wb");
}

#else /* !_WIN32 */

/* ------------------------------------------------------------------ */
/* POSIX                                                                */
/* ------------------------------------------------------------------ */

void
lg_term_init(void)
{
}

int
lg_isatty(int fd)
{
	return isatty(fd);
}

int
lg_tty_color(int fd)
{
	return isatty(fd);
}

void
lg_set_binary(FILE *f)
{
	(void)f;
}

static struct termios saved_term;
static int echo_is_off;

static void
echo_signal(int sig)
{
	tcsetattr(STDIN_FILENO, TCSAFLUSH, &saved_term);
	signal(sig, SIG_DFL);
	raise(sig);
}

int
lg_echo_off(void)
{
	struct termios noecho;

	if (!isatty(STDIN_FILENO) || tcgetattr(STDIN_FILENO, &saved_term) != 0)
		return 0;
	noecho = saved_term;
	noecho.c_lflag &= ~(tcflag_t)ECHO;
	if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &noecho) != 0)
		return 0;
	echo_is_off = 1;
	signal(SIGINT, echo_signal);
	signal(SIGTERM, echo_signal);
	return 1;
}

void
lg_echo_restore(void)
{
	if (echo_is_off) {
		signal(SIGINT, SIG_DFL);
		signal(SIGTERM, SIG_DFL);
		tcsetattr(STDIN_FILENO, TCSAFLUSH, &saved_term);
		echo_is_off = 0;
	}
}

FILE *
lg_tmpfile(void)
{
	return tmpfile();
}

int
lg_make_temp(char *path, size_t n, const char *prefix)
{
	const char *dir = getenv("TMPDIR");
	int fd;

	if (dir == NULL || *dir == '\0')
		dir = "/tmp";
	if (snprintf(path, n, "%s/%s-XXXXXX", dir, prefix) >= (int)n)
		return -1;
	fd = mkstemp(path);
	if (fd < 0)
		return -1;
	close(fd);
	return 0;
}

int
lg_setenv(const char *name, const char *value)
{
	return setenv(name, value, 1);
}

void
lg_unsetenv(const char *name)
{
	unsetenv(name);
}

const char *
lg_self_path(const char *argv0)
{
	return argv0;
}

int
lg_spawn_wait(const char *exe, char *const argv[])
{
	pid_t pid;
	int status;

	fflush(NULL);
	pid = fork();
	if (pid < 0)
		return -1;
	if (pid == 0) {
		execvp(exe, argv);
		_exit(127);
	}
	if (waitpid(pid, &status, 0) != pid)
		return -1;
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

int
lg_exec(const char *exe, char *const argv[])
{
	return execvp(exe, argv);
}

/* ---- secure random bytes / private key files ---- */
int
lg_random(void *buf, size_t n)
{
	FILE *f = fopen("/dev/urandom", "rb");
	size_t got;

	if (f == NULL)
		return -1;
	got = fread(buf, 1, n, f);
	fclose(f);
	return got == n ? 0 : -1;
}

FILE *
lg_create_private(const char *path)
{
	int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);

	return fd < 0 ? NULL : fdopen(fd, "wb");
}

#endif /* _WIN32 */

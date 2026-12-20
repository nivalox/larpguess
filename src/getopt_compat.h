/*
 * getopt_compat.h - getopt_long() for platforms that lack it (MSVC)
 *
 * Only used when LARP_NEED_GETOPT is defined. Include it after the system
 * headers: it renames the public names to lg_* so that it can also be
 * tested next to a C library that has its own.
 *
 * This file is under the same license as the rest of the project.
 */
#ifndef _LARPGUESS_GETOPT_COMPAT_H
#define _LARPGUESS_GETOPT_COMPAT_H

#define no_argument		0
#define required_argument	1
#define optional_argument	2

struct option {
	const char *name;
	int has_arg;
	int *flag;
	int val;
};

#define getopt_long	lg_getopt_long
#define optarg		lg_optarg
#define optind		lg_optind
#define opterr		lg_opterr
#define optopt		lg_optopt

extern char *lg_optarg;
extern int lg_optind, lg_opterr, lg_optopt;

int lg_getopt_long(int argc, char *const argv[], const char *optstring,
    const struct option *longopts, int *longindex);

#endif /* _LARPGUESS_GETOPT_COMPAT_H */

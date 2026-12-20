/*
 * getopt_compat.c - getopt_long() for platforms that lack it (MSVC)
 *
 * Follows GNU behaviour where larpguess depends on it: options may follow
 * the file names (non-options are permuted to the end), "--" ends option
 * parsing, long options can be abbreviated when unambiguous and take their
 * argument as --name=value or --name value.
 *
 * This file is under the same license as the rest of the project.
 */
#include <stdio.h>
#include <string.h>

#include "getopt_compat.h"

#undef getopt_long
#undef optarg
#undef optind
#undef opterr
#undef optopt

char *lg_optarg;
int lg_optind = 1, lg_opterr = 1, lg_optopt = '?';

static char *nextchar;		/* next short option inside a cluster */
static int first_non;		/* start of the skipped non-options, 0 = none */
static int opt_start;		/* argv index of the option being parsed */

/* Move the option words [from, to) in front of the non-options
 * [first_non, from). */
static void
permute(char **argv, int from, int to)
{
	int nnon = from - first_non, nopt = to - from, i;
	char *tmp;

	if (first_non == 0 || nnon == 0)
		return;
	/* rotate the block [first_non, to) left by nnon, in place */
	for (i = 0; i < nnon; i++) {
		int k;

		tmp = argv[first_non];
		for (k = first_non; k < to - 1; k++)
			argv[k] = argv[k + 1];
		argv[to - 1] = tmp;
	}
	first_non += nopt;
}

static int
finish(char **argv, int argc)
{
	(void)argv;
	(void)argc;
	if (first_non)
		lg_optind = first_non;
	first_non = 0;
	nextchar = NULL;
	return -1;
}

static void
complain(const char *prog, const char *fmt, const char *what, int ch)
{
	if (!lg_opterr)
		return;
	fprintf(stderr, "%s: ", prog);
	if (ch)
		fprintf(stderr, fmt, ch);
	else
		fprintf(stderr, fmt, what);
	fputc('\n', stderr);
}

int
lg_getopt_long(int argc, char *const av[], const char *optstring,
    const struct option *longopts, int *longindex)
{
	char **argv = (char **)av;
	const char *prog = argv[0];
	int quiet = optstring[0] == ':';

	lg_optarg = NULL;

	if (lg_optind == 0)	/* caller asked for a reset */
		lg_optind = 1, first_non = 0, nextchar = NULL;

	if (nextchar == NULL || *nextchar == '\0') {
		nextchar = NULL;
		for (;;) {
			char *a;

			if (lg_optind >= argc)
				return finish(argv, argc);
			a = argv[lg_optind];
			if (a[0] != '-' || a[1] == '\0') {
				if (!first_non)
					first_non = lg_optind;
				lg_optind++;
				continue;
			}
			if (a[1] == '-' && a[2] == '\0') {
				opt_start = lg_optind++;
				permute(argv, opt_start, lg_optind);
				return finish(argv, argc);
			}
			break;
		}
		opt_start = lg_optind;
		if (argv[lg_optind][1] == '-') {
			/* long option */
			char *name = argv[lg_optind] + 2, *eq = strchr(name, '=');
			size_t len = eq ? (size_t)(eq - name) : strlen(name);
			int i, match = -1, nmatch = 0;

			lg_optind++;
			for (i = 0; longopts && longopts[i].name; i++) {
				if (strncmp(longopts[i].name, name, len) != 0)
					continue;
				if (strlen(longopts[i].name) == len) {
					match = i;
					nmatch = 1;
					break;
				}
				if (match < 0 || longopts[i].has_arg !=
				    longopts[match].has_arg ||
				    longopts[i].flag != longopts[match].flag ||
				    longopts[i].val != longopts[match].val)
					nmatch++;
				if (match < 0)
					match = i;
			}
			if (nmatch > 1) {
				complain(prog, "option '--%s' is ambiguous", name, 0);
				permute(argv, opt_start, lg_optind);
				lg_optopt = 0;
				return '?';
			}
			if (match < 0) {
				complain(prog, "unrecognized option '--%s'", name, 0);
				permute(argv, opt_start, lg_optind);
				lg_optopt = 0;
				return '?';
			}
			if (longindex)
				*longindex = match;
			if (eq) {
				if (longopts[match].has_arg == no_argument) {
					complain(prog, "option '--%s' doesn't allow an argument",
					    longopts[match].name, 0);
					permute(argv, opt_start, lg_optind);
					lg_optopt = longopts[match].val;
					return '?';
				}
				lg_optarg = eq + 1;
			} else if (longopts[match].has_arg == required_argument) {
				if (lg_optind >= argc) {
					complain(prog, "option '--%s' requires an argument",
					    longopts[match].name, 0);
					permute(argv, opt_start, lg_optind);
					lg_optopt = longopts[match].val;
					return quiet ? ':' : '?';
				}
				lg_optarg = argv[lg_optind++];
			}
			permute(argv, opt_start, lg_optind);
			if (longopts[match].flag) {
				*longopts[match].flag = longopts[match].val;
				return 0;
			}
			return longopts[match].val;
		}
		nextchar = argv[lg_optind] + 1;
		lg_optind++;
	}

	/* short option */
	{
		int c = (unsigned char)*nextchar++;
		const char *spec = c == ':' ? NULL : strchr(optstring, c);

		if (spec == NULL) {
			complain(prog, "invalid option -- '%c'", NULL, c);
			lg_optopt = c;
			if (*nextchar == '\0')
				permute(argv, opt_start, lg_optind);
			return '?';
		}
		if (spec[1] == ':') {
			if (*nextchar != '\0') {
				lg_optarg = nextchar;
				nextchar = NULL;
			} else if (spec[2] == ':') {
				nextchar = NULL;	/* optional, none given */
			} else if (lg_optind < argc) {
				nextchar = NULL;
				lg_optarg = argv[lg_optind++];
			} else {
				nextchar = NULL;
				complain(prog, "option requires an argument -- '%c'",
				    NULL, c);
				lg_optopt = c;
				permute(argv, opt_start, lg_optind);
				return quiet ? ':' : '?';
			}
		}
		if (nextchar == NULL || *nextchar == '\0')
			permute(argv, opt_start, lg_optind);
		return c;
	}
}

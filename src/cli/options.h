/* shared names from options.c; included through app.h */
#ifndef LG_OPTIONS_H
#define LG_OPTIONS_H

enum { OPT_COLOR = 256, OPT_NOCOLOR, OPT_NOFOIL, OPT_SIGNATURE, OPT_SIGN,
       OPT_VERIFY, OPT_KEYGEN, OPT_PUBLIC,
       OPT_LARPONLY, OPT_CLEAN, OPT_DRYRUN, OPT_WIPE, OPT_STRONG, OPT_CLASSIC, OPT_YES, OPT_SOURCE };

enum { VERB_NONE = 0, VERB_HIDE, VERB_READ, VERB_SCAN, VERB_HELP,
       VERB_VERSION, VERB_MENU, VERB_KEYGEN, VERB_SELFTEST, VERB_INFO,
       VERB_CLEAN, VERB_FINGERPRINT, VERB_UPDATE };

extern const struct option longopts[];
int parse_verb(const char *w);

#endif /* LG_OPTIONS_H */

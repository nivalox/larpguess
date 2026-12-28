/* shared names from args.c; included through app.h */
#ifndef LG_ARGS_H
#define LG_ARGS_H

char * join_name(char **argv, int n);
void need_number(int opt, const char *arg);
void warn_ignored(const char *seen, int reading, int second, int blob, int jpeg);

#endif /* LG_ARGS_H */

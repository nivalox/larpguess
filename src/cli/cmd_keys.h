/* shared names from cmd_keys.c; included through app.h */
#ifndef LG_CMD_KEYS_H
#define LG_CMD_KEYS_H

void cmd_selftest(void);
void cmd_fingerprint(const char *progname, int argc, char **argv);
void cmd_keygen(const char *keygen_name);

#endif /* LG_CMD_KEYS_H */

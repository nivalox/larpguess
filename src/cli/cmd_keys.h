/* shared names from cmd_keys.c; included through app.h */
#ifndef LG_CMD_KEYS_H
#define LG_CMD_KEYS_H

void cmd_selftest(void);
void cmd_fingerprint(const char *progname, int argc, char **argv);
void cmd_keygen(const char *keygen_name);
void cmd_sign_file(const char *progname, int argc, char **argv);
void cmd_verify_file(const char *progname, int argc, char **argv);
int release_key(unsigned char pub[ED_PUBLEN]);
int verify_file(const char *path, const char *sigfile, const unsigned char pub[ED_PUBLEN]);

#endif /* LG_CMD_KEYS_H */

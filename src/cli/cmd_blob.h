/* shared names from cmd_blob.c; included through app.h */
#ifndef LG_CMD_BLOB_H
#define LG_CMD_BLOB_H

void blob_run(int type, char **argv, int argc, const char *datafile, const char *key, const char *verify_path, int dopublic, int sealed_only, int dryrun);

#endif /* LG_CMD_BLOB_H */

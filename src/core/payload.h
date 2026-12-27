/* shared names from payload.c; included through app.h */
#ifndef LG_PAYLOAD_H
#define LG_PAYLOAD_H

int print_preview(FILE *f, FILE *tmp, long size);
int larp_retrieve(bitmap *bm, int flags, const char *pass, u_char **out, int *outlen);
int public_retrieve(bitmap *bm, int flags, u_char **out, int *outlen);
void check_trailer(const u_char *data, int *datalen, const char *verify_path, int public_ok);

#endif /* LG_PAYLOAD_H */

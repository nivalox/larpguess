/* Non-image carriers: the finished payload is stored whole (no bit walk). */
#ifndef LG_BLOB_H
#define LG_BLOB_H

#include <stddef.h>

enum { BLOB_NONE = 0, BLOB_TXT, BLOB_MP3, BLOB_MP4 };

int blob_type(const char *path);	/* by extension */

/* Both return a malloc'd buffer, or NULL with *err set. */
unsigned char *blob_hide(int type, const unsigned char *cover, size_t clen,
    const unsigned char *pay, size_t plen, size_t *outlen, const char **err);
unsigned char *blob_find(int type, const unsigned char *d, size_t len,
    size_t *plen, const char **err);

#endif

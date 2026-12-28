/* shared names from extract.c; included through app.h */
#ifndef LG_EXTRACT_H
#define LG_EXTRACT_H

extern int steg_trace;
u_char * steg_retrieve(int *len, bitmap *bitmap, iterator *iter, struct arc4_stream *as, int flags);

#endif /* LG_EXTRACT_H */

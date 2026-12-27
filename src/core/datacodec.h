/* shared names from datacodec.c; included through app.h */
#ifndef LG_DATACODEC_H
#define LG_DATACODEC_H

u_char * encode_data(u_char *data, int *len, struct arc4_stream *as, int flags);
u_char * decode_data(u_char *encdata, int *len, struct arc4_stream *as, int flags);

#endif /* LG_DATACODEC_H */

/* shared names from embed.c; included through app.h */
#ifndef LG_EMBED_H
#define LG_EMBED_H

extern int steg_offset[MAX_SEEK];
extern int steg_foil;
extern int steg_foilfail;
extern int steg_stat;
int do_embed(bitmap *bitmap, u_char *filename, char *key, u_int klen, config *cfg, stegres *result);

#endif /* LG_EMBED_H */

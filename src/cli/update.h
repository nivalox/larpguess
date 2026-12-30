/* shared names from update.c; included through app.h */
#ifndef LG_UPDATE_H
#define LG_UPDATE_H

const char *newer_version(void);
void update_notice(FILE *f);
void cmd_update(int yes, int from_source);

#endif /* LG_UPDATE_H */

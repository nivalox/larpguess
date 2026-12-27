/* shared names from handlers.c; included through app.h */
#ifndef LG_HANDLERS_H
#define LG_HANDLERS_H

handler * get_handler(char *path);
const char * handler_name(const handler *h);
void unsupported_format(const char *path);

#endif /* LG_HANDLERS_H */

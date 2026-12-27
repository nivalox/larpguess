/* shared names from files.c; included through app.h */
#ifndef LG_FILES_H
#define LG_FILES_H

void mmap_file(char *name, u_char **data, int *size);
void munmap_file(u_char *data, int len);
extern char tmp_sig_path[512];
extern char tmp_pub_path[512];
extern char *cleanup_path;
FILE * open_output(char *path);
void finish_output(FILE *f);
int same_file(const char *a, const char *b);
void at_exit_cleanup(void);
char * literal_message_file(const char *text);
char * stdin_message(void);
void commit_file(const char *tmp, const char *target);
int is_symlink(const char *path);
int sync_file(FILE *f);
void plain_file(const char *what, const char *path, struct stat *st);
int files_equal(const char *a, const char *b);

#endif /* LG_FILES_H */

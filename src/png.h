/*
 * png.h - PNG carrier handler
 *
 * This file is under the same license as the rest of the project.
 */
#ifndef _PNG_H
#define _PNG_H

#define PNG_SIGNATURE	"\x89PNG\r\n\x1a\n"

extern handler png_handler;

image *read_png(FILE *fin);
void write_png(FILE *fout, image *image);

#endif /* _PNG_H */

/*
 * jsteg.h -- the one LarpGuess hook in this library.
 *
 * The application must define steg_use_bit() (LarpGuess: carriers/jpg.c).
 * It sees every DCT coefficient while encoding and single-pass decoding,
 * and returns the value to store.
 */

#ifndef JSTEG_H
#define JSTEG_H

short steg_use_bit (unsigned short temp);

#endif /* JSTEG_H */

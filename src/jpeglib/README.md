# jpeglib

The JPEG library inside LarpGuess: the Independent JPEG Group's libjpeg 6b
(27-Mar-1998) with a steganography hook and fixes. It was called
`jpeg-6b-steg` up to LarpGuess 0.7.3.

This software is based in part on the work of the Independent JPEG Group.
The original terms and notes are in [README](README), which must stay with
these files, unaltered. The changes made to the library are listed below.

## Build

```sh
cp jconfig.cfg jconfig.h      # LarpGuess's configure does this for you
make -f makefile.ansi         # builds libjpeg.a
```

## The hook

Your program must define one function, declared in `jsteg.h`:

```c
short steg_use_bit(unsigned short coefficient);
```

The encoder calls it for each quantised coefficient and stores what it returns.
The single-pass decoder calls it for each coefficient it reads. Without it the
library does not link. To leave coefficients unchanged, return the argument.

The decoder hook does not run for progressive or other multi-scan files, so
data cannot be read back from those.

## Changes from libjpeg 6b

Hook:

- `jcdctmgr.c`, `jdcoefct.c`: call `steg_use_bit()`, declared in `jsteg.h`.

Security and safety:

- `jdmarker.c`: reject a scan that names a component twice (CVE-2013-6629);
  clear the Huffman value table before filling it (CVE-2013-6630); check the
  table number before using it as an index.
- `jmemmgr.c`: no division by zero on a zero width (CVE-2018-11212); size sums
  stop at `LONG_MAX` instead of overflowing; large `JPEGMEM` values are capped.
- `jmemnobs.c`: honor `max_memory_to_use` and `JPEGMEM` (CVE-2020-14152).
  0, the default, means no limit. There is no backing store, so an image that
  needs more than the limit fails with an error.
- `jdhuff.c`, `jdphuff.c`: range-check Huffman table numbers before indexing;
  no signed overflow in the DC predictor.
- `jdhuff.c`, `jchuff.c`, `jidctred.c` and the other DCT files: no undefined
  shifts of negative values (`LEFT_SHIFT` in `jpegint.h`).
- `jerror.c`, `jerror.h`: bounded message formatting.

Syntax and build:

- `JPP()`, `JMETHOD()`, `register` and `FAR` are no longer used in the code.
  The macros are still defined for programs written against 6b. 16-bit
  `far` pointer builds are not supported.
- `makefile.ansi` builds only the library.

This list covers the changes made for LarpGuess; `change.log` is IJG's own.

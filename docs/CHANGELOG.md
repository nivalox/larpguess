# Update log

## 0.7.5 - 2026-12-30

- Renamed `src/jpeg-6b-steg/` to `src/jpeglib/`.
- Fixed security bugs in the bundled libjpeg (CVE-2013-6629, CVE-2013-6630,
  CVE-2018-11212, CVE-2020-14152) and undefined behavior found by fuzzing.
- Updated old C syntax in the bundled libjpeg.
- Editing a bundled libjpeg file now rebuilds the library.
- `larp update` now builds from source by itself when there is no ready-made
  build that works on your device.
- File formats are unchanged.
- New Year theme in the README, and new folder READMEs.

## 0.7.3 - 2026-12-29

- `larp update` installs the ready-made build for your device; `--source` compiles it instead.
- A GitHub workflow builds and publishes releases.
- Added `larp update` to install the newest version from GitHub.
- An outdated version now says so next to the version number, in `--version`, help and the menu.

## 0.7.2 - 2026-12-27

- Flags that can't do anything now say so instead of being silently ignored.
- `-r image` now prints the message, like `read image`.
- Running a flag on one image with no message now says what to type.
- A missing message in an image now gets a plain explanation.
- `-p`, `-s`, `-i` and `-x` refuse values that aren't numbers.
- `-s` or `-i` on text, audio or video no longer switches to the default key.
- `-f` is only listed when it is built in.
- `read` with no file in a terminal no longer waits for input.
- Piping a PNG or JPEG into `read` now says why it can't be used.
- `larp -m image.png` now saves a copy showing where the hidden data sits.
- `-m` now warns that it has no effect on JPEG.

## 0.7.1 - 2026-12-27

- Fixed undefined behavior in the bundled libjpeg, including a table index that
  was used before it was checked when reading a corrupt JPEG.
- Fixed `clean` passing a null pointer on an empty file.
- Split the engine, menu and key commands into their own files.
- Merged `io/`, `commands/` and `stego/` into `util/`, `cli/` and `core/`.
- Moved `info/` and `assets/` into `docs/`, and `man/` and `completions/` into
  `extras/`.
- Added the project structure to the README.
- File formats are unchanged.

## 0.7.0 - 2026-12-25

- Hiding without a passphrase now makes a public message; use `-k` to encrypt.
- `--classic` keeps the old default-key format.
- Added `clean` to remove hidden data, with `-o` to keep the original.
- Added `info` to show capacity and whether hidden data is visible.
- Added `--strong` encryption (Argon2id and ChaCha20-Poly1305).
- Added `--wipe`, `--dry-run`, `fingerprint` and `-` for standard input.
- Added Info and Clean to the interactive menu.
- `--help` warns when a newer version is out.
- Unsupported formats now say why.
- `LARPGUESS_NO_HOLIDAY=1` turns off holiday greetings.
- Added shell completions for bash, zsh and fish.
- Release tarballs are reproducible and come with SHA-256 files.
- Added a threat model in `info/THREAT-MODEL.md`.
- Split `larpguess.c` into `cli`, `commands`, `core` and `io` folders.
- Files made by 0.6.8.5 still read.

## 0.6.8.5 - 2026-12-24

- The menu banner shows the larpmas icon during Christmas week.
- CLI accent colors now follow the holiday.
- Holiday themes on the website last a week, then revert.
- Added `larpmas.png` alongside the normal icon.

## 0.6.8 - 2026-12-23

- The website and menu banner show holiday themes for a week around each
  holiday, then return to normal.
- Every long option now has a short form, such as `--pub`, `--vf` and `--nc`.
- Added `larp-histogram` and `larp-seek` as helper aliases.
- Added `info/DOCUMENTATION.md` with every command and option.
- Moved the changelog and contributing guide to `info/`, and the Windows build
  script to `windows/`.
- Restored the full installation instructions, including the manual build.

## 0.6.7 - 2026-12-23

- New short commands: `h`, `r`, `s`, `m`, `v`, `hp`, `kg` and `st`. Installed
  builds also answer to `larp`.
- `--lo` is now short for `--larponly`.
- `hide` and `read` now show progress for text, audio and video files.
- The interactive menu banner shows the new icon in ASCII.
- Added a Windows installer and precompiled Linux and Termux downloads, all
  built by the `build` workflow.
- Added a website with features, install and usage guides.
- New work is under the BSD 2-Clause License. The original OutGuess terms moved
  to `LICENSE.outguess`.
- Updated the README and project links.

## 0.6.6 - 2026-12-22

- `hide` and `read` now accept an unquoted cover name with spaces.
- The usage error now tells you to quote names with spaces.
- With a passphrase, `read` no longer accepts a public payload from text, audio
  or video files.
- `--larponly` keys are now salted per message and costlier to guess. 0.6.5
  files still open; 0.6.5 can't read new ones.
- Keys are wiped after use, and the man page lists the new formats.

## 0.6.5 - 2026-12-22

### New features

- `hide` and `read` now take `.txt`, `.md`, `.mp3`, `.m4a`, `.mp4`, `.m4v` and
  `.mov` covers. `--public`, `--sign` and `--verify` work on them.
- Text files carry the data as zero-width characters. Audio and video files
  carry it in a tag or box that players skip.
- `--larponly`: a format only LarpGuess reads, with its own bit placement,
  SHA-512 based encryption and a tamper check. Adds 48 bytes per message.
  Text, audio and video covers always use it unless `--public` is given.
- New round-trip tests in `tests/blob.sh`.

### Known limits

- Data in text, audio and video files can be found by inspecting the file.
  Re-encoding, re-tagging or stripping invisible characters removes it.
- Payloads are limited to 65535 bytes, including overhead.
- `scan`, `-D`, `-e` and `-m` work on images only.

## 0.6 - 2026-12-21

**Check your old images.** Builds before 0.6 could silently cut off the end of a
hidden message (about 3-4 hides in 100 in testing, on every image type). Test
important images and hide them again from the original message.

### Data loss and silent corruption (fixed)

- A hide could lose the end of the message, even with the right passphrase.
  Seeds that walk off the image are now rejected. Output is unchanged whenever
  the old output was complete.
- A failed embed, a message over 64 KiB or a full disk (PPM) could report
  success.
- Using one image as both input and output destroyed it. Hiding in place now
  works, and extracting onto the image itself is refused.
- A failed extract deleted an existing output file.
- `-D` without `-K` silently dropped the second message; it is now an error.
- A `-K` passphrase over 127 characters wrote out of bounds and lost the message.

### Crashes and memory errors (fixed)

- Wrong passphrase (divide by zero, reads past the bitmap).
- Flat-color or grayscale images saved as JPEG.
- Oversized dimensions in PNM or JPEG headers.
- Short data with `-e`.
- `hide -d` writing past the argument list.
- An over-long stamp inside a crafted image.

### Smaller fixes

- A stamp can no longer inject terminal escape codes.
- Valid ASCII PNM files without a trailing newline are accepted.
- `larpguess-histogram` counted run lengths wrongly.
- `larpguess-extract` exits 0 on success.
- Ctrl-C at the passphrase prompt restores terminal echo.
- `seek_script` handles filenames with spaces, and its test now really embeds.

### New features

- PNG carriers (built-in codec, no libpng or zlib).
- Native Windows build (`build-windows.cmd`: MSVC, MinGW-w64 or clang), Windows
  tests and CI that uploads the `.exe`.
- `--public`: plain-text messages anyone can extract without a passphrase,
  framed with a CRC-32 and optionally signed.
- `--signature[=TEXT]`, `--sign`, `--verify`, `keygen` and `selftest`, using
  built-in Ed25519. A key stored in an image is never trusted on its own.

### Project changes

- `version.txt` is the only place the version is set: the program, the autotools
  and Windows builds and the man pages all read it. Tests check `--version`.
- Source is grouped into `src/carriers`, `crypto`, `stego`, `util` and `tools`.
- `doc/` is now `docs/`; `ChangeLog` and `NEWS` are merged into this file.
- New regression tests in `tests/robust.sh`.

### Known limits

- `steg_adjust_errors` clears a lock at index `i` where `priority[i]` looks
  intended (inherited from OutGuess). Fixing it would change `-e` output.
- On small images a message may not fit exactly; a warning is printed. Use `-e`
  when hiding and reading, or a bigger image.

## Earlier releases (OutGuess)

```
OutGuess 0.4
------------
2021-09-02 - Joao Eriberto Mota Filho <eriberto@eriberto.pro.br>

   [ Daniel T. Borelli ]

 - Fixed 'Unknown data type' for .pnm files.

   [ Joao Eriberto Mota Filho ]

 - Clarified licensing for src/golay.c. Many thanks to Robert Morelos-Zaragoza.
   See details in doc/LICENSE.golay.
 - Enabled CI test for .pnm files.

OutGuess 0.3
------------
2021-08-20 - Joao Eriberto Mota Filho <eriberto@eriberto.pro.br>

   [ Joao Eriberto Mota Filho ]

 - Created CI test for GitHub.
 - Created CONTRIBUTING file.
 - Migrated manpage to txt2man.
 - Moved documents to /doc.
 - Moved all source code to /src.
 - Re-made all installation system from zero.
 - Reviewed and updated README file.

   [ Robin Vobruba ]

 - Added option -h.
 - Fixed issues with .ppm files.
 - Lots of changes and important improvements in source code.

OutGuess 0.2.2
--------------
2019-01-21 - Joao Eriberto Mota Filho <eriberto@eriberto.pro.br>
 - Using a right compiler to fix cross compiling issues.
   See Debian bug #913545 for details.

OutGuess 0.2.1
--------------
2018-11-11 - Joao Eriberto Mota Filho <eriberto@eriberto.pro.br>

   [ Joao Eriberto Mota Filho ]

 - Added a NEWS file.
 - Fixed an issue in configure.in and allow autoreconf.
 - Fixed some GCC warnings.
 - Fixed some spelling errors in final binaries.
 - Fixed spelling errors in outguess manpage.
 - Removed the jpeg-6b-steg/configure file because it have
   not a source code. See Debian bug #882538 for details.
 - Removed old CVS directories.

   [ Chris Rorvick ]

 - Some fixes from Chris Rorvick's GitHub repository[1]:
    * Fixed printf format strings.
    * Fixed segfault when encoding PNM images.
    * Pass struct size to memset(), not pointer size.

   [1] https://github.com/crorvick/outguess

   [ Debian Project ]

 - Added manpage for seek_script. This manpage was written for Debian Project
   by Samuele Giovanni Tonon <samu@debian.org>.
 - Changes outguess.c to match outguess-extract. Fix from Debian patch
   10_avoid-direct-changes.patch. Thanks to Samuele Giovanni Tonon
   <samu@debian.org>.
 - Use an alternative pre-built Makefile. Fix from Debian patch
   60_generate-configure.patch. Thanks to Frédéric Bonnard <frediz@debian.org>.


OutGuess 0.2
------------
2000-01-20 - Niels Provos <provos@citi.umich.edu>
 - Use statistical corrections to defend against steganalysis.

2000-04-01 - Niels Provos <provos@citi.umich.edu>
 - A lot of cleanup.
 - Use all DCT coefficients for JPG now.  This version is not any more
   compatible with the previous versions.

OutGuess 0.13b
--------------
1999-08-06 - Niels Provos <provos@citi.umich.edu>
 - Add additional statistics for analysis purposes.
 - Fix a bug that changed bits in searching mode.

OutGuess 0.13
-------------
1999-07-18 - Niels Provos <provos@citi.umich.edu>

- With ECC introduce errors where possible to avoid changing bits
  with high detectability.
- Add statistics for changed bits distribution via -t flag
- Give a weight to each bit to indicate its detectability.

OutGuess 0.12
-------------
1999-07-10 - Niels Provos <provos@citi.umich.edu>

- Make the Golay encoding work with tolerating 3 bit errors.

OutGuess 0.11
-------------
1999-07-07 - Niels Provos <provos@citi.umich.edu>

- Via configure allow compilation on other systems than OpenBSD
- Pass a parameter to the destination handler, for JPEG it is the
  compression quality, but e.g. for wav or mp3 it could be frequency
  and sample rate.
- Output the total number of bits changed for easier batch processing.
- Reduce the number of bit errors allowed in the Golay code from 3 to
  2 per 23-bit block.

OutGuess 0.1
------------

1999-07-05 - Niels Provos <provos@citi.umich.edu>
```

## Earlier release notes (OutGuess NEWS)

```
OutGuess 0.3
------------

This version was fully reorganized. All source files were moved to /src, all
documents to /doc, etc. The autotools was fully reimplemented from zero. Some
documents were added and the README was reviewed. Some other improvements were
added.

 -- Joao Eriberto Mota Filho <eriberto@eriberto.pro.br>  Fri, 10 Aug 2021 18:06:28 -0300

OutGuess 0.2.1
--------------

The project is alive in GitHub. You are welcome to help.

This version is fully based in 0.2 version. All patches available in Debian
was applied here. Some fixes from Chris Rorvick[1] also are applied. I did
other adjustments too.

[1] https://github.com/crorvick/outguess

The jpeg-6b-steg/configure was removed because it have not a source code. See
more details here[2]. It is not a problem because we need static library
libjpeg.a only and we have a alternative Makefile to provide it inside the
same directory.

[2] https://bugs.debian.org/882538

 -- Joao Eriberto Mota Filho <eriberto@eriberto.pro.br>  Sun, 11 Nov 2018 19:52:23 -0200
```

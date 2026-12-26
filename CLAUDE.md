# CLAUDE.md

Guidance for Claude (and other AI assistants) working in this repository.

## What this is

LarpGuess is a fork of [OutGuess](https://github.com/resurrecting-open-source-projects/outguess) 0.4,
a universal steganography tool (PPM/PNM/PNG/JPEG, txt/md, mp3 and mp4-family carriers). It keeps OutGuess' embedding
format, and adds C23 / modern-toolchain fixes, colored output, long options
and an interactive menu. Written in C, built with GNU autotools.

## Build, test, run

```sh
./setup.sh                # autoreconf -i, configure, make, then offers to install `larpguess`
./setup.sh -n -c          # build only + run tests (no install prompt)
./setup.sh -y -p DIR      # unattended install to DIR
./setup.sh uninstall      # remove what setup.sh installed
make check                # runs the TESTS list in tests/Makefile.am (image round-trips, aliases, sign, public, robust, blob, clean, compat, seek_script)
src/larpguess --help
src/larpguess keygen <name> | selftest | menu
src/larpguess hide|read|scan ...   # command words handled in main() (parse_verb); short forms h r s m v hp kg st; classic -d/-r still work
```

`setup.sh` replaced `autogen.sh`. It re-execs itself under bash when started with `sh`, so
its first lines must stay POSIX-sh compatible; everything after may use bash features. It logs
to `setup.log` (git-ignored) and shows a progress bar per stage; `-d`/`--detail` (alias `-v`) streams the full output instead. Plain `autoreconf -i && ./configure && make`
still works.

- Coefficient arrays (`bitmap.data`, `bitmap.detect`) are `signed char` on purpose: plain `char` is unsigned on
  aarch64 Linux/Android. Check portability on x86 with
  `CFLAGS='-O0 -g -funsigned-char -fsanitize=address,undefined' ./setup.sh -n -c`.
- Needs: a C compiler, `make`, `autoconf`, `automake`. CI (`.github/workflows/full-check.yml`; `build.yml` covers Windows and release files)
  does build via `setup.sh`, `make clean`, rebuild, install/uninstall, `make check`.
- `configure` copies `src/jpeg-6b-steg/jconfig.cfg` to `jconfig.h` (git-ignored, generated).
- The bundled libjpeg is built through `src/Makefile.am` (`makefile.ansi`) with the
  compiler passed in as `CC`, so `-std=gnu23` etc. propagate to it.
- Tests run from `tests/` and call `../src/larpguess`; they embed `message.txt` into the
  sample images and grep for the message after extraction.
- Do not commit generated files (`configure`, `Makefile.in`, `config.h`, `jconfig.h`, ...).
  `./setup.sh clean` (before configure) or `make distclean` remove them.

## Layout

| Path | Purpose |
| --- | --- |
| `src/larpguess.c/.h` | `main`, option parsing, embed/retrieve logic (`do_embed`, `steg_embed`, `steg_retrieve`, ECC encode/decode) |
| `src/util/ui.c/.h` | Colors, status lines, interactive menu (fork addition) |
| `src/carriers/jpg.c/.h` | JPEG carrier handler (DCT coefficients, statistics preservation) |
| `src/carriers/pnm.c/.h` | PNM/PPM carrier handler |
| `src/carriers/png.c/.h` | PNG carrier handler; self-contained inflate/deflate, reuses the PNM bit functions |
| `src/carriers/blob.c/.h` | txt/md (zero-width characters), mp3 (APEv2 item), mp4/m4a/m4v/mov (`free` box); payload stored whole, driven by `blob_run` |
| `src/crypto/larp.c/.h` | `--larponly`: passphrase-derived placement key, encryption and HMAC-SHA512 tag; 48 bytes overhead |
| `src/crypto/sig.c/.h`, `src/crypto/ed25519.c/.h` | hidden stamp + Ed25519 signature trailer appended to the message before embedding (`LGS1` magic at the end; absent unless --signature/--sign is used); self-contained SHA-512/Ed25519, verified against RFC 8032 by `larpguess selftest` and against Python `cryptography`. Also the `--public` frame (`LGP1` + payload + CRC-32): `lgs_pub_wrap/unwrap` |
| `src/util/compat.c/.h` | all POSIX/Windows differences (`lg_*`); `windows.h` is only included here because it clashes with libjpeg's `boolean`/`INT32` |
| `windows/build-windows.cmd`, `windows/` | native Windows build and tests (no autotools); needs `LARP_NEED_GETOPT` only for MSVC |
| `src/stego/iterator.c/.h` | Seeded bit iterator that picks which bits to modify |
| `src/crypto/arc.c/.h` | ARC4 keystream, key derivation via MD5 |
| `src/stego/golay.c/.h` | Golay error-correcting code |
| `src/crypto/md5.c/.h`, `src/util/err.c/.h` | Compiled only if the system lacks `MD5Update` / `warnx` |
| `src/tools/histogram.c` | `larpguess-histogram` helper |
| `src/tools/seek_script` | Shell helper installed as `seek_script` |
| `setup.sh` | Build/test/install helper (see above) |
| `scripts/package.sh`, `scripts/install.sh` | Precompiled Linux/Termux tarballs and their installer |
| `windows/installer.iss` | Inno Setup installer (per user, adds `larp` and PATH) |
| `.github/workflows/build.yml` | Windows tests and release packages, kept 14 days |
| `vercel.json` | Serves `website/` |
| `src/jpeg-6b-steg/` | Vendored, patched IJG libjpeg 6b |
| `website/` | Static site, see Website below |
| `assets/` | Official icon |
| `man/` | Man pages (`create-man.sh` regenerates them from the `.txt` sources) |

## Conventions and gotchas

- The version is set only in `version.txt`; add a `info/CHANGELOG.md` entry with each bump.
- New source files go in `src/Makefile.am`, `windows/build-windows.cmd` and `scripts/package.sh`.
  `package.sh` reads the libjpeg file list from `windows/build-windows.cmd`.
- Command words are in `parse_verb`. `larp` is made by the hooks in `src/Makefile.am`,
  `scripts/install.sh`, and as a copy by the Windows build and installer.
- `tests/compat/` holds files made by 0.6.8.5 (`tests/compat.sh`). They must keep reading, and deterministic embeds must stay byte-identical. Blob covers with a key are salted and random on every run (also in 0.6.8.5), so those are checked by cross-reading only.
- `--lo` is an alias of `--larponly`.
- `blob_run` prints status to stderr, because stdout may carry the message.
- Image handlers are also picked by content (`sniff_handler`).
- `join_name` rejoins unquoted names with spaces for `hide`/`read`; it must never
  guess when the first word is itself a file.
- Text/audio/video covers use `--larponly` unless `--public`. Changing `larp.c` or
  `blob.c` formats breaks files already made. Tests: `tests/blob.sh`, `tests/robust.sh`.
- With a passphrase, a public payload must be refused unless `--public` is given.
- `lgo_open` tries salted keys first, then the unsalted 0.6.5 keys. Keep both.
  The bit-placement key on images is still unsalted, because it is needed to find the salt.
- **Embedding format compatibility is sacred.** Files embedded by older builds (and by
  upstream OutGuess 0.4) must still extract. After touching `larpguess.c`, `jpg.c`,
  `pnm.c`, `iterator.c`, `arc.c` or `golay.c`, embed the same input with the old and new
  binary and `cmp` the outputs; they should be byte-identical.
- The bit walk can leave the image. Embedding must treat that as a failed seed, and reading
  must use `checked_retrbyte`. Test round trips with `cmp`, not `grep`: the loss is at the end.
- Known and left alone, because fixing it changes `-e` output: `steg_adjust_errors` clears
  `locked` at index `i` where `priority[i]` looks intended (inherited from OutGuess).
- **Public payloads (`--public`)** are plain text: `STEG_PUBLIC` skips the ARC4 XOR in
  `encode_data`/`decode_data` and the bits are placed with the fixed key `LGS_PUBLIC_KEY`.
  Reading with no -k/$LARPGUESS_KEY probes for one first (`public_retrieve`, `STEG_PROBE`),
  then runs the unchanged classic path. The probe must never print, exit or read out of
  bounds (it uses `probe_retrbyte`), because it runs on every key-less read, including
  images that hold something else. An embedded public key is never proof of identity:
  only `--verify <pub>` may produce "Signature valid" for a public payload.
- **Plain `char` signedness differs by platform** (unsigned on aarch64 Linux/Android, signed on
  x86). Use `u_char` for raw bytes/bit buffers and `signed char` where a signed value
  is really meant (e.g. DCT coefficient data in `jpg.c`). Passphrases are `char *`
  strings; they are cast to bytes only at the MD5 call in `arc4_initkey`.
- Keep the build warning-clean under both GCC and Clang (`-Wall -Wextra -Wpointer-sign`;
  Clang additionally flags `-Wmacro-redefined`, `-Wshift-negative-value`,
  `-Wabsolute-value`, `-Wunused-result`). Prefer fixing types over adding casts; use a cast
  only at a genuine bytes-vs-string boundary.
- Vendored libjpeg: keep edits minimal and behavior-preserving, and mention them in
  `docs/` if they are non-trivial.
- `ui_print` style tags (`{grn}`, `{/}`, ...) are dropped when output is not a color
  terminal, so plain output stays byte-identical for scripts. Don't break that.
- Style: tabs, K&R-ish BSD layout (return type on its own line), matching existing files.
- Licensing: `LICENSE` (BSD 2-Clause) covers new work; inherited code keeps
  `LICENSE.outguess`, with the Niels Provos advertising clause; Golay code has
  its own terms in `docs/LICENSE.golay`. Keep copyright headers intact.

## Website and branding

Static, no build step: `website/{index,install,usage}.html`, `assets/css/` (base,
layout, components, loader), `assets/js/` (loader, copy, reveal, demo).

- When commands, options or formats change, update the website and README too.
- Links to files on GitHub use the `master` branch.
- The official icon is `assets/icon.png`, copied to `website/assets/img/`.
  Colors: blue #1a4c9c, cream #f6e8da, black #1d1d1b. The ASCII version is in
  `ui_banner()` in `src/util/ui.c`.

## Docs and layout

- `info/` holds `DOCUMENTATION.md`, `CHANGELOG.md` and `CONTRIBUTING.md`. Update
  `DOCUMENTATION.md` with any command or option change.
- Every long option has a short long form in `longopts`. Helper aliases are
  `larp-histogram` and `larp-seek`.
- `configure.ac`, `Makefile.am`, `setup.sh`, `version.txt` and `vercel.json` stay
  in the root, where autotools, users and Vercel expect them.

Holiday themes (3 days either side of the day): `website/assets/js/holiday.js` with `holiday.css`, and `holiday_today()` in `src/util/ui.c`. Keep the two lists in step. Preview with `?holiday=halloween` or `LARPGUESS_DATE=2027-10-31`. The README greeting is edited by hand.

`assets/larpmas.png` is the Christmas icon. The website swaps to it in `holiday.js`; the README uses it until changed by hand.

`assets/icon.png` (normal) and `assets/larpmas.png` (Christmas) must both stay. Copies live in `website/assets/img/`, and both are listed in `Makefile.am`.

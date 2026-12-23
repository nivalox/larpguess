# LarpGuess

<p align="center"><img src="assets/icon.png" alt="LarpGuess icon" width="180"></p>

#### larpguess - universal steganographic tool

> LarpGuess is a fork of [OutGuess](https://github.com/resurrecting-open-source-projects/outguess)
> 0.4 (Niels Provos and others). It keeps the same embedding format and
> license, and adds C23 / modern toolchain fixes, colored output, long
> options, an interactive menu and a one-step `setup.sh` installer.

## Table of contents

1. [Quick start](#quick-start)
2. [What is LarpGuess?](#what-is-larpguess)
3. [Installation](#installation)
   - [setup.sh](#setupsh-recommended) / [options](#setupsh-options) / [Termux](#termux-android) / [Windows](#windows-native) / [manual build](#manual-build) / [uninstall](#uninstalling)
4. [Usage](#usage)
   - [Hide and extract](#hide-and-extract-a-message) / [Passphrases](#passphrases) / [Formats and capacity](#supported-formats-and-capacity) / [JPEG quality](#jpeg-quality) / [Two messages](#two-messages-plausible-deniability) / [Stamps and signatures](#stamps-and-signatures) / [Public payloads](#public-payloads-no-passphrase) / [Interactive menu](#interactive-menu) / [Names with spaces](#file-names-with-spaces) / [Text, audio, video](#text-audio-and-video-covers) / [Scripting](#scripting-and-color)
5. [Option reference](#option-reference)
6. [Recipes](#recipes)
7. [Helper programs](#helper-programs)
8. [How it works](#how-it-works)
9. [Security notes and limitations](#security-notes-and-limitations)
10. [Troubleshooting](#troubleshooting)
11. [Testing](#testing)
12. [Development](#development)
13. [Embedded modified JPEG library](#embedded-modified-jpeg-library)
14. [Acknowledgments](#acknowledgments) / [Author](#author)

## Quick start

```sh
git clone https://github.com/nivalox/larpguess && cd larpguess
./setup.sh                 # builds it, then offers to install the `larpguess` command
```

Then:

```sh
# hide a file inside a picture
larpguess -k "passphrase" -d secret.txt cover.jpg out.jpg
# read it back
larpguess -k "passphrase" -r out.jpg secret.out
# or run it with no arguments in a terminal for the interactive menu
larpguess

# the same thing with the short commands
larpguess hide -k "passphrase" secret.txt cover.jpg out.jpg
larpguess read -k "passphrase" out.jpg secret.out
larpguess scan -k "passphrase" *.jpg      # which of these hide something?
```

If you chose not to install, call the binary directly: `src/larpguess ...`.

## What is LarpGuess?

LarpGuess is a universal steganographic tool that allows the insertion of hidden
information into the redundant bits of data sources. The nature of the data
source is irrelevant to the core of LarpGuess. The program relies on data
specific handlers that will extract redundant bits and write them back after
modification. Currently only the PPM (Portable Pixel Map), PNM (Portable Any
Map), PNG, and JPEG image formats are supported (plus [text, audio and video files](#text-audio-and-video-covers)), although LarpGuess could use any
kind of data, as long as a handler were provided.

Steganography is the art and science of hiding that communication is happening.
Classical steganography systems depend on keeping the encoding system secret,
but modern steganography are detectable only if secret information is known,
e.g. a secret key. Because of their invasive nature steganography systems leave
detectable traces within a medium's characteristics. This allows an
eavesdropper to detect media that has been modified, revealing that secret
communication is taking place. Although the secrecy of the information is not
degraded, its hidden nature is revealed, defeating the main purpose of
Steganography.

For JPEG images, LarpGuess preserves statistics based on frequency counts. As a
result, tests based on those frequency counts are not able to detect the
presence of steganographic content (see
[Security notes](#security-notes-and-limitations) for what that does and does
not cover). Before embedding data into an image, LarpGuess can determine the
maximum message size that can be hidden while still being able to maintain
statistics based on frequency counts.

LarpGuess uses a generic iterator object to select which bits in the data should
be modified. A seed can be used to modify the behavior of the iterator. It is
embedded in the data along with the rest of the message. By altering the seed,
LarpGuess tries to find a sequence of bits that minimizes the number of changes
in the data that have to be made.

A sample output from LarpGuess is as follows:

```
Reading dscf0001.jpg....
JPEG compression quality set to 75
Extracting usable bits: 40059 bits
Correctable message size: 21194 bits, 52.91%
Encoded 'snark.bz2': 14712 bits, 1839 bytes
Finding best embedding...
    0:  7467(50.6%)[50.8%], bias  8137(1.09), saved:   -13, total: 18.64%
    1:  7311(49.6%)[49.7%], bias  8079(1.11), saved:     5, total: 18.25%
    4:  7250(49.2%)[49.3%], bias  7906(1.09), saved:    13, total: 18.10%
   59:  7225(49.0%)[49.1%], bias  7889(1.09), saved:    16, total: 18.04%
59, 7225: Embedding data: 14712 in 40059
Bits embedded: 14744, changed: 7225(49.0%)[49.1%], bias: 7889, tot: 40032, skip: 25288
Foiling statistics: corrections: 2590, failed: 1, offset: 122.585494 +- 239.664983
Total bits changed: 15114 (change 7225 + bias 7889)
Storing bitmap into data...
Writing foil/dscf0001.jpg....
```

Additionally, LarpGuess allows to hide multiple messages in the data. Thus, it
also provides plausible deniability. It keeps track of the bits that have been
modified previously and locks them. A `(23,12,7)` Golay code is used for error
correction to tolerate collisions on locked bits. Artificial errors are
introduced to avoid modifying bits that have a high bias.

Currently LarpGuess can insert only two different messages. This is an
experimental feature.

### What the fork adds

- PNG support (no libpng needed: the codec is built in)
- Native Windows build with `build-windows.cmd` (MSVC, MinGW-w64 or clang), no Cygwin/WSL
- `setup.sh`: one-step build, test and install (see below)
- Builds cleanly with modern compilers (GCC and Clang, C23 / `-std=gnu23`),
  including on 64-bit ARM where plain `char` is unsigned
- Long options for everything (`--key`, `--data`, `--retrieve`, ...)
- Colored status output on terminals (off for pipes, `NO_COLOR=1`, `--color=never`)
- Passphrase from `$LARPGUESS_KEY` so it stays out of the process list
- Interactive menu when started without arguments in a terminal
- Installed helper names: `larpguess-histogram`, `seek_script`

## Installation

### setup.sh (recommended)

`setup.sh` replaces the old `autogen.sh`. From the source directory:

```sh
./setup.sh
```

It works the same if you start it with `sh setup.sh`: it detects that it is not
running under bash and re-launches itself with bash automatically.

What it does, step by step:

1. **Checks tools.** Needs `make`, a C compiler and, the first time,
   `autoconf`, `automake` (`autoreconf`). If something is missing it prints the
   package-manager command for your system (pkg, apt, dnf, pacman, apk, brew)
   and stops.
2. **Generates `configure`** (`autoreconf -i`) when it does not exist yet or
   `configure.ac` is newer.
3. **Configures and compiles** with parallel make. Output goes to `setup.log`
   so the screen stays readable; if a step fails, the last lines of the log are
   shown. Use `-d`/`--detail` to watch everything live.
4. **Optionally runs the tests** (`--check`).
5. **Asks whether to install `larpguess` as a real terminal command.** If you
   say yes you pick where it goes:

   | Choice | Location | Needs root |
   | --- | --- | --- |
   | 1 (default) | `~/.local` | no |
   | 2 | `/usr/local` | uses `sudo` if the directory is not writable |
   | 3 | any directory you type | depends |

   On Termux the default is `$PREFIX` automatically. As root the default is `/usr/local`.
6. **Fixes your `PATH` if needed.** If the install directory is not on `PATH`,
   it offers to append an `export PATH=...` line to `~/.bashrc` or `~/.zshrc`
   (never without asking), and then verifies the installed command runs.

Installed files: `larpguess`, `larpguess-histogram`, `seek_script` (in
`<prefix>/bin`) and the man pages (in `<prefix>/share/man/man1`).

### setup.sh options

| Option | Meaning |
| --- | --- |
| `-y`, `--yes` | Answer yes to every question and use the default prefix. Does not edit your shell rc file. |
| `-n`, `--no-install` | Build only; do not ask about installing. |
| `-c`, `--check` | Run `make check` after building. |
| `-p`, `--prefix DIR` | Install prefix (skips the location question). |
| `-j`, `--jobs N` | Parallel make jobs (default: number of CPUs). |
| `-d`, `--detail` | Show all build detail logs live instead of the progress bar (`-v`, `--verbose` still work). |
| `clean` | Remove generated autotools files (only valid before `./configure` has been run; otherwise use `make distclean`). |
| `uninstall` | Remove what this script installed (remembers the prefix in `.larpguess-prefix`). |
| `-h`, `--help` | Show help. |

Examples:

```sh
./setup.sh -c                       # build, run tests, then ask about installing
./setup.sh -y                       # fully unattended install to the default location
./setup.sh -y -p /opt/larpguess     # unattended, custom prefix
./setup.sh -n                       # just build; binary is src/larpguess
CC=clang ./setup.sh                 # pick a compiler
```

When stdin is not a terminal (CI, pipes) the script never blocks on questions:
it uses the defaults, and only installs when you pass `--yes`.

### Termux (Android)

```sh
pkg install clang make autoconf automake libtool git
git clone https://github.com/nivalox/larpguess && cd larpguess
./setup.sh
```

The install goes to `$PREFIX/bin`, which is already on `PATH`, so `larpguess`
works in new and existing sessions right away. This build has been used on
`aarch64-unknown-linux-android`.

### Windows (native)

No Cygwin, MSYS or WSL is needed to *run* LarpGuess; it builds with the plain
Windows toolchains and has no dependencies (libjpeg is compiled in). From a
Visual Studio "Developer Command Prompt", or any prompt where MinGW-w64 `gcc`
or `clang` is on `PATH` (for example `winget install MSYS2.MSYS2`, then the
UCRT64 toolchain):

```bat
build-windows.cmd            :: picks msvc, gcc or clang; or name one: build-windows.cmd gcc
windows\run-tests.cmd        :: smoke tests of build\larpguess.exe
build\larpguess.exe hide -k pass secret.txt cover.png out.png
```

Works in `cmd.exe`, PowerShell and Windows Terminal (ANSI colors and UTF-8 are
switched on automatically; `*.jpg` wildcards are expanded by the program).
Notes: the interactive menu, `scan`, passphrase prompts and the stdin/stdout
filter mode behave as on Unix; file names with non-ASCII characters depend on
the console code page; `seek_script` and `larpguess-histogram` are not built.
The GitHub workflow `.github/workflows/build.yml` builds and tests both the
MSVC and MinGW variants on every push.

### Manual build

If you prefer the classic autotools sequence:

```sh
autoreconf -i        # what setup.sh runs for you
./configure
make
make check           # optional
sudo make install    # or: make install prefix="$HOME/.local"
```

The bundled libjpeg needs a `jconfig.h`. `./configure` creates it from
`src/jpeg-6b-steg/jconfig.cfg` for you (the `--with-generic-jconfig` switch is
still accepted for compatibility but is no longer needed). If you want a custom
one, pick a template (`head -n 1 src/jpeg-6b-steg/jconfig.*`), copy it to
`src/jpeg-6b-steg/jconfig.h` and edit it *after* `./configure`.

LarpGuess has been tested on OpenBSD, Linux (x86-64 and aarch64), Android
(Termux), Solaris and AIX.

### Uninstalling

```sh
./setup.sh uninstall        # uses the prefix saved at install time
./setup.sh uninstall -p /usr/local
```

or `make uninstall prefix=<where you installed>`. Any PATH line added to your
shell rc file is left in place (it is harmless).

## Usage

```
larpguess [options] [<input file> [<output file>]]
```

By default LarpGuess embeds; with `-r` it retrieves. The data format is chosen
from the file name extension (see [formats](#supported-formats-and-capacity)).

### Hide and extract a message

```sh
# embed the contents of secret.txt into cover.jpg, writing out.jpg
larpguess -k "correct horse battery" -d secret.txt cover.jpg out.jpg

# extract it again into recovered.txt
larpguess -k "correct horse battery" -r out.jpg recovered.txt
```

The message can be any file (text, an archive, ...). Compress and/or encrypt it
yourself first if it is large or sensitive, e.g. `tar czf - docs | gpg -c > secret.bin`.
The key is required to find the data: with a wrong key you get garbage or an
error, not a hint that something is hidden.

### Short commands: hide, read, scan

The classic options always work. As an easier alternative, start with a command word:

| Command (aliases) | Same as | Notes |
| --- | --- | --- |
| `hide <msg> <cover> [out]` (`embed`, `write`, `encode`) | `-d <msg> <cover> <out>` | `<msg>` is a file, or any other text which is then hidden as is: `larpguess hide "meet at 9" cover.jpg out.jpg`. Without `[out]` the result is saved as `cover-hidden.jpg`. |
| `read <image> [out]` (`extract`, `reveal`, `decode`, `show`) | `-r <image> <out>` | Without `[out]` the message is printed to the screen. A failed read leaves no empty output file behind. |
| `scan <image>...` (`check`, `probe`, `detect`) | - | Tries to read each image with your key (`-k`), with and without error correction, and reports `FOUND`, `MAYBE` (binary data, possibly a false positive) or `none`. It can only find messages hidden with that key. |
| `menu`, `help`, `version` | `-M`, `-h`, `-V` | |

All the usual options (`-k`, `-e`, `-p`, ...) go anywhere after the command word.

### Passphrases

- `-k, --key <key>` on the command line is visible in `ps` and shell history.
- Prefer the environment: `LARPGUESS_KEY="..." larpguess -d secret.txt cover.jpg out.jpg`
  (or `read -rs LARPGUESS_KEY; export LARPGUESS_KEY`).
- The same key must be used to embed and to retrieve. Keys are case sensitive.

### Supported formats and capacity

| Extension | Format | Notes |
| --- | --- | --- |
| `.jpg`, `.jpeg` | JPEG | Statistics-preserving; re-compressed on write (see quality below). |
| `.ppm`, `.pnm` | Portable Pixel Map / Any Map | 8-bit (max value 255), binary. Bigger files, simplest format. |
| `.png` | PNG | Lossless, so the least significant bit of every colour sample is used, as with PPM. Grayscale, RGB, palette, 1/2/4/8 bits, interlaced or not. 16-bit PNGs are refused. Palette images come out as RGB, low bit depths as 8-bit. The alpha channel is never touched. Gamma, colour profile and DPI chunks are kept; text, timestamps and other metadata are dropped, and the output is a plain non-interlaced 8-bit PNG (it can be larger than the input, because the built-in encoder is simple). |
| `.txt`, `.md` | Text | Invisible Unicode characters spread over spaces and line breaks. |
| `.mp3` | MP3 audio | An APEv2 item that players skip. |
| `.m4a`, `.mp4`, `.m4v`, `.mov` | MP4 family | A `free` box that players skip. |

Extensions are not case sensitive. An existing image with another name is recognised by its content, but an output image needs a listed extension. Text, audio and video covers take payloads up to 65535 bytes (see [details](#text-audio-and-video-covers)). The capacity notes below apply to images.

With no file names LarpGuess works as a filter on PPM data (stdin to stdout).

Capacity depends on the image. During embedding, LarpGuess prints
`Extracting usable bits: N bits` and, for JPEG, `Correctable message size`. A
hidden message must fit in clearly less than the usable bits (in the sample
above 14 712 bits were stored in 40 059); the less of the capacity you use, the
fewer bits change and the harder detection becomes. Photos with texture and
noise carry more than flat images. If the message is too large, LarpGuess says
so and stops without writing a file.

### JPEG quality

`-p, --param <quality>` sets the JPEG compression quality used when writing the
output (75 to 100, default 75). Higher quality means more usable bits, but a
larger file, and the output quality should look plausible for where the image
came from.

```sh
larpguess -p 90 -k pass -d secret.txt cover.jpg out.jpg
```

Note that the input is decoded and re-encoded, so the output file is never
byte-identical to the input apart from the hidden data.

### Two messages (plausible deniability)

LarpGuess can hide a second message under a second key. Options written in
capital letters belong to the second message.

```sh
# embed two messages (error correction on the 2nd)
larpguess -k "decoy pass" -d decoy.txt -E -K "real pass" -D real.txt cover.jpg out.jpg

# retrieve the first
larpguess -k "decoy pass" -r out.jpg first.txt
# retrieve the second (note -e)
larpguess -k "real pass" -e -r out.jpg second.txt
```

If someone forces you to reveal a key, you can give the first one. Only two
messages are supported, and this feature is experimental. `-x, --derive <n>`
lets LarpGuess derive up to `n` replacement keys for the second message when the
chosen key cannot be embedded.

### Interactive menu

Run `larpguess` (or `larpguess --menu`) in a terminal with no arguments to get a
guided menu for hiding and extracting without remembering options. When input or
output is not a terminal the menu is not shown, so scripts are unaffected.

### Scripting and color

- Colors appear only on terminals. Force with `--color=always`, disable with
  `--color=never`, `--no-color` or `NO_COLOR=1`.
- With colors off, output is plain text, safe to parse.
- Progress information is written to **stderr**, extracted data goes to the
  output file (or stdout in filter mode).
- Exit status is non-zero on errors (bad key format, missing file, message too
  large, ...), so `larpguess ... || handle_error` works.

## Stamps and signatures

LarpGuess can hide a small **stamp** and an **Ed25519 signature** together with
your message. Both travel inside the same keyed bit stream as the message, so
they are only readable with the passphrase, and a message hidden without these
options is exactly what it always was. The cryptography is built in (no
OpenSSL/GnuPG needed, identical on Windows, Linux and Termux).

```sh
larpguess keygen alice                       # alice.key (secret), alice.pub (public)

# stamp only: tag an image with "larpguess" or your own text (needs the =)
larpguess -k pass --signature cover.png out.png
larpguess -k pass --signature="(c) Alice 2026" cover.png out.png

# sign the message (stamp optional)
larpguess -k pass -d msg.txt --sign alice.key --signature=Alice cover.png out.png
larpguess hide --sign alice.key secret.txt cover.png out.png   # short form

# read: shows the stamp and checks the signature
larpguess -k pass -r out.png msg.txt
larpguess -k pass --verify alice.pub -r out.png msg.txt        # pin the signer
```

- The signature covers the stamp and the message. If it does not verify, the
  message is **not written** and the exit status is 3.
- Without `--verify`, the key inside the image is used and its fingerprint is
  printed; compare it with the one `keygen` showed to know who signed. With
  `--verify <pub>`, any other key, or no signature, is rejected.
- `keygen` never overwrites existing keys. Keep `*.key` private (it is created
  with owner-only permissions on Unix); share the `*.pub`.
- The stamp is at most 200 bytes. Message + stamp + signature must stay under
  64 KiB, and the trailer costs 6 bytes for a stamp, 102 bytes for a signature
  (the public key is embedded so anyone can check integrity).
- Only the first message (`-d`) is signed, not the `-D` second one.
- `hide --signature <cover> <out>` (two image arguments) is a stamp without a
  message text.
- A signature proves the hidden message is unchanged and came from the holder
  of the key; it does not prove who owns the image. Anyone who can read the
  message (they know the passphrase) can also re-embed it unsigned.

## Public payloads (no passphrase)

Normally a message is **encrypted** with your passphrase and hidden at places
that depend on it. With `--public` the message is hidden as **plain text** at
places that depend only on a fixed, published key, so anyone can extract it
without a passphrase. Use it for announcements and signed statements that
should be readable by everybody, not for secrets.

```sh
larpguess keygen tno                                    # tno.key (secret), tno.pub (share this)

# hide: a public message signed with the secret key
larpguess --public --sign tno.key --signature="THE NUL ORDER" \
    -d message.txt cover.png output.png

# extract and check it against the author's public key; no passphrase, no -k
larpguess --verify tno.pub -r output.png extracted.txt

# extract without checking anything (the author is then NOT verified)
larpguess -r output.png extracted.txt
```

Three different things are involved, and LarpGuess reports each one separately
(on stderr, when it reads):

| What | How it is stored | What it gives you |
| --- | --- | --- |
| **Encrypted payload** (`-k`, the default) | Encrypted with the passphrase, bits placed by the passphrase | Secrecy: only people who know the passphrase can read it |
| **Public payload** (`--public`) | Plain text, bits placed by a fixed published key, framed with `LGP1` + CRC-32 | Nothing secret: anyone can read it. The CRC only catches damage |
| **Signature** (`--sign`, checked with `--verify`) | Ed25519 over the exact message bytes (and stamp), inside either kind of payload | Integrity and authorship, but only against a public key you trust |

Reading shows `Payload: public - plain text, no passphrase` for a public payload
(and says when it is unsigned). Encrypted payloads print no such line.

- **The key inside the image is not proof of identity.** Anybody can sign a
  public message with a key of their own. Without `--verify <pub file>` LarpGuess
  prints `Signature consistent with the key inside the image ... author NOT
  verified` and never `Signature valid`. Get `*.pub` from the author through a
  channel you trust (compare the fingerprint `keygen` printed) and pass it to
  `--verify`.
- With `--verify`, a wrong key, a modified message, a damaged payload or a
  missing signature is rejected: nothing is written and the exit status is 3
  (bad or missing signature) or 1 (damaged or no public payload).
- When neither `-k` nor `$LARPGUESS_KEY` is given, `-r` looks for a public
  payload first and falls back to the classic default key, so existing messages
  hidden without `-k` still read exactly as before. `-r --public` looks only for
  a public payload. If you hid with `-e`, read with `-e`.
- `--public` cannot be combined with `-k`, `-K` or `-D`; it ignores
  `$LARPGUESS_KEY`.
- The signature covers the exact message bytes you hide, not a copy re-encoded
  by the tool. The public frame adds 8 bytes, so message + stamp + signature +
  8 must stay under 64 KiB.
- Public messages are **less stealthy**: plain text is not whitened by the
  passphrase keystream (its bits are less random), and the bit positions are
  public. Anyone who suspects an image can read it, or detect it more easily.

## Option reference

Capital-letter options configure the second message.

| Short | Long | Description |
| --- | --- | --- |
| `hide` / `read` / `scan` | - | Short commands, see [Short commands](#short-commands-hide-read-scan) |
| `-d <file>` | `--data` | Embed this file |
| `-D <file>` | `--data2` | Second file to embed |
| `-r` | `--retrieve` | Extract a hidden message instead of embedding |
| `-k <key>` | `--key` | Passphrase (or `$LARPGUESS_KEY`) |
| `-K <key>` | `--key2` | Passphrase for the second message |
| `-e` / `-E` | `--ecc` / `--ecc2` | Use error-correcting encoding (first / second message) |
| `-s <n>` / `-S <n>` | `--start` / `--start2` | Initial iterator seed; without `-i` no search is done |
| `-i <n>` / `-I <n>` | `--iterations` / `--iterations2` | Upper limit (max 65535) for the search for a good seed |
| `-x <n>` | `--derive` | Number of derived keys to try for the second message |
| `-p <param>` | `--param` | Parameter for the output handler (JPEG quality 75-100) |
| `-f` | `--fourier` | Fourier transform the modified image |
| `-m` | `--mark` | Mark pixels that were modified (to visualise changes) |
| `-t` | `--stats` | Print statistics on redundant bit usage; repeat for more detail |
| `-F[+-]` | `--no-foil` | Statistical steganalysis foiling; on by default, `-F-` / `--no-foil` turns it off |
| | `--signature[=TEXT]` | Hide a stamp (default `larpguess`) next to the message (write `=TEXT`, no space) |
| | `--sign <key file>` | Sign the hidden message with a secret key (Ed25519) |
| | `--verify <pub file>` | When reading: only accept a valid signature by this key; with no `-k`, public payloads are read without a passphrase |
| | `--public` | Hide the message as plain text that needs no passphrase (excludes `-k`/`-K`/`-D`); with `-r`, read only public payloads |
| | `--larponly` | Hide in a format only LarpGuess reads; OutGuess cannot extract it. `-r` detects it. Excludes `--public`/`-D`/`-K`; adds 48 bytes |
| | `keygen <name>` / `selftest` | Make `<name>.key` + `<name>.pub`; run the built-in crypto known-answer tests |
| `-M` | `--menu` | Interactive menu |
| | `--color[=auto\|always\|never]`, `--no-color` | Color control |
| `-V` | `--version` | Print version |
| `-h` | `--help` | Print help |

### Command aliases

| Command | Short | Also | Does |
| --- | --- | --- | --- |
| `larpguess` | `larp` | | The program itself (installed builds) |
| `hide` | `h` | `embed`, `write`, `encode` | Hide a message |
| `read` | `r` | `extract`, `reveal`, `decode`, `show` | Read a message |
| `scan` | `s` | `check`, `probe`, `detect` | Look for hidden messages |
| `menu` | `m` | | Interactive menu |
| `help` | `hp` | | Help |
| `version` | `v` | | Version |
| `keygen` | `kg` | | Make a signing key pair |
| `selftest` | `st` | | Crypto self test |

```sh
larp h -k pass "meet at 9" cover.jpg out.jpg
larp r -k pass out.jpg
```

`--lo` is short for `--larponly`.

Environment: `LARPGUESS_KEY` (passphrase), `NO_COLOR` (disable colors).
`man larpguess` has the same information in man-page form.

## Recipes

```sh
# 1. See how much a cover image can hold, without keeping the result
larpguess -t -k x -d small.txt cover.jpg /tmp/probe.jpg

# 2. Hide a whole directory
tar czf - project/ | gpg --symmetric -o payload.gpg
larpguess -k "pass" -d payload.gpg cover.jpg holiday.jpg

# 3. Higher capacity JPEG output
larpguess -p 95 -k "pass" -d payload.gpg cover.jpg holiday.jpg

# 4. Passphrase not in the process list
read -rs LARPGUESS_KEY; export LARPGUESS_KEY
larpguess -d secret.txt cover.jpg out.jpg
larpguess -r out.jpg secret.out

# 5. Pick the best cover from a folder of JPEGs
echo "my secret" > /tmp/fortune
seek_script            # writes the best result to out.jpg

# 6. Visualise what was changed
larpguess -m -k pass -d secret.txt cover.ppm marked.ppm

# 7. Use in a pipeline (PPM filter mode)
cat cover.ppm | larpguess -k pass -d secret.txt > out.ppm
```

## Helper programs

- **`seek_script`**: tries every `*.jpg` in the current directory with the
  message in `/tmp/fortune` and keeps the image that needs the fewest changed
  bits (copied to `out.jpg`). Because the cover content does not matter to
  you, picking the best-fitting cover is a cheap way to improve stealth.
  Edit the variables at the top of the script (`MESSAGE`, `FILES`, `ARGS`) to
  adapt it.
- **`larpguess-histogram`**: small analysis tool that reads a raw bit dump
  (a 32-bit bit count followed by the bytes) and prints a histogram of bit
  values and run lengths. Mainly useful when developing or studying the
  embedding; most users will never need it.

## How it works

1. **Extract redundant bits** from the carrier: the low bits of pixel samples
   for PPM/PNM, the quantised DCT coefficients for JPEG.
2. **Encode the message** (optionally with a Golay error-correcting code) and
   derive an RC4-style key stream and a bit iterator from your passphrase.
3. **Choose which bits to touch**: the iterator walks the redundant bits in a
   key-dependent pseudo-random order. LarpGuess tries many seeds (`-i`) and
   keeps the one needing the fewest changes. The seed and message length are
   stored in the data so the receiver can recover them with just the key.
4. **Foil statistics** (JPEG, `-F`): bits that were not used for the message
   are adjusted so the histogram of coefficient values stays as it was.
5. **Write the carrier back**, for JPEG by re-compressing the modified
   coefficients.

Retrieval repeats steps 1-3 with the same key and decodes the stored message.

## Security notes and limitations

Read this before relying on LarpGuess for anything important.

- **Steganography hides that a message exists; it does not replace encryption.**
  Encrypt sensitive payloads yourself (for example with GnuPG or `age`) before
  embedding.
- The built-in key handling (MD5 plus an ARC4 key stream) is from 1999. It is
  fine for obscuring the bit positions but is not modern cryptography. Use a
  long random passphrase.
- Frequency-count statistics are preserved, but steganalysis research has moved
  on since OutGuess was written; modern classifiers use richer features. Treat
  the "undetectable" claim as applying to simple histogram tests only, and keep
  messages small relative to the capacity.
- Use each cover image **once** and never publish the original next to the
  modified file; comparing the two reveals the changes.
- Re-saving, resizing, filtering or re-compressing the output (social media
  uploads, messengers, ...) destroys the hidden data. Send the file as an
  untouched file or archive.
- The command-line `-k` option can leak your passphrase through `ps` and shell
  history. Use `$LARPGUESS_KEY`.
- The two-message mode is experimental.

## Troubleshooting

| Symptom | Likely cause / fix |
| --- | --- |
| `setup.sh: bash is required` | Install bash (`pkg install bash`, `apt install bash`), then re-run. |
| `missing: autoreconf automake autoconf` | Install them as printed by the script, e.g. `pkg install autoconf automake libtool` on Termux. |
| Build fails | Open `setup.log` (or re-run with `./setup.sh -d`). Include its last lines when reporting a bug. |
| `larpguess: command not found` after install | The install directory is not on `PATH`. Run `source ~/.bashrc`, open a new terminal, or add `export PATH="$HOME/.local/bin:$PATH"`. |
| `Unknown data type` | The file is not a JPEG/PNG/PPM/PNM image. `.jpg` and `.jpeg` are accepted, and other names are recognized by their content; an *output* file still needs a `.jpg`/`.jpeg`/`.png`/`.ppm`/`.pnm` name. |
| Extracted message has a wrong last character | Small images cannot always hold a message exactly; add `-e` when hiding **and** when reading, or use a bigger image. |
| Message too large / `Failed to find embedding` | Use a bigger or noisier image, a higher `-p` quality, a smaller (compressed) message, or `--no-foil`. |
| Extraction prints garbage or `Extracted datalen is too long` | Wrong key, wrong `-e` flag for the second message, or the image was modified after embedding. |
| `Unsupported value range` | PNM must be 8-bit (max value 255). |
| `PNG: 16-bit PNG is not supported` | Convert to 8 bits per channel first, e.g. `magick in.png -depth 8 out.png`. |
| Colors show up as `^[[32m` in a log file | Use `--color=never` or `NO_COLOR=1`. |
| `make install` permission denied | Use `./setup.sh` (it uses sudo when needed) or pick a user prefix, `-p ~/.local`. |

## Testing

```sh
make check          # or: ./setup.sh -c
```

The suite embeds `tests/message.txt` into the sample JPG, PNG, PNM and PPM images (the PNG fixtures come from `tests/make_png_fixtures.py`),
extracts it and checks the text, tests stamps/signatures (`tests/sign.sh`, plus an RFC 8032 known-answer self-test via `larpguess selftest`), tests public payloads (`tests/public.sh`: round trips, wrong keys, damaged and tampered images, encrypted-workflow compatibility), crash and data-loss regressions (`tests/robust.sh`), and tests `seek_script`. CI runs a full build,
install, uninstall and test cycle on every push (`.github/workflows/full-check.yml`).

If you change the embedding code, also verify that the output is
byte-identical to a build of the previous version for the same input and key,
so existing images keep working.

## Development

Source layout:

| Path | Purpose |
| --- | --- |
| `src/larpguess.c` | main program, embed/retrieve, option parsing |
| `src/util/ui.c` | colors, status lines, interactive menu |
| `src/carriers/jpg.c`, `src/carriers/pnm.c`, `src/carriers/png.c` | carrier handlers (`png.c` has its own inflate/deflate) |
| `src/crypto/sig.c`, `src/crypto/ed25519.c` | stamp/signature trailer, public-payload frame, key files; self-contained SHA-512 + Ed25519 |
| `src/util/compat.c`, `src/util/getopt_compat.c`, `windows/` | Windows portability layer, `getopt_long` for MSVC, hand-written `config.h` |
| `build-windows.cmd` | native Windows build (no autotools) |
| `src/stego/iterator.c`, `src/crypto/arc.c`, `src/stego/golay.c`, `src/crypto/md5.c` | bit selection, key stream, error correction, hashing |
| `src/jpeg-6b-steg/` | bundled, patched libjpeg 6b |
| `tests/` | shell tests run by `make check` |
| `man/` | man pages (regenerated from `.txt` with `man/create-man.sh`, needs `txt2man`) |
| `setup.sh` | build/install helper |

Guidelines are in [CLAUDE.md](CLAUDE.md) (also useful for human contributors):
keep builds warning-free on GCC and Clang, keep the embedding format
compatible, and use `u_char` for raw bytes, `signed char` where signedness
matters.

## Help this project

Bug reports, ideas and pull requests are welcome at https://github.com/nivalox/larpguess.

If you are interested in helping, read the [CONTRIBUTING.md](CONTRIBUTING.md) file.

## Embedded modified JPEG library

LarpGuess needs a modified version of the JPEG library. Currently, the original
lib (without changes) is available at https://www.ijg.org/files/. The tarball
name for version 6b is `jpegsrc.v6b.tar.gz` (or `jpegsr6b.zip`).

There is a complete document about the JPEG in
`src/jpeg-<version>-steg/install.doc` in LarpGuess source code (this is plain
text, not a traditional
*.doc*).

The .diff file used to modify the original JPEG library is available at `/doc`
in LarpGuess source code.

## Acknowledgments

LarpGuess uses code from the following projects.
Attributions can also be found in the sources.

* Markus Kuhn's Stirmark software,
  see [docs/STIRMARK-README](docs/STIRMARK-README)
* the Independent JPEG Group's JPEG software,
  see [src/jpeg-6b-steg/README](src/jpeg-6b-steg/README)
* the Arc4 random number generator for OpenBSD, (C) 1996 by
  David Mazieres <dm@lcs.mit.edu>
* free MD5 code by Colin Plumb

For determining the redundant bits out of a JPEG image,
the `jpeg-jsteg-v4` patches by Derek Upham <upham@cs.ubc.ca> were helpful.

Special thanks to:

* Robert Morelos-Zaragoza <morelos_zaragoza@yahoo.com>, author of golay.c,
  that gently agreed to change its licensing to BSD.
* Dug Song <dugsong@monkey.org> for helping with the original configure file,
* Andrew Reiter <andrewr@rot26.net> for testing on Solaris.

## Author ##

LarpGuess was originally developed by Niels Provos <provos@citi.umich.edu>,
under the BSD software license. It is completely free for any use including
commercial.

LarpGuess is maintained at https://github.com/nivalox/larpguess

## Website

A static site (features, install and usage guides) lives in `website/`. It has no build step.

```
website/
  index.html  install.html  usage.html
  assets/css/  base, layout, components, loader
  assets/js/   loader, copy, reveal, demo
```

Deploy on Vercel from the repository root (`vercel.json` serves `website/`), or preview with `python3 -m http.server -d website`.

## License

New work is under the [BSD 2-Clause License](https://github.com/nivalox/larpguess/blob/master/LICENSE). Code inherited from OutGuess keeps its [original terms](https://github.com/nivalox/larpguess/blob/master/LICENSE.outguess).

### Windows installer

Download `LarpGuess-Setup-<version>.exe` from Releases and run it. It installs for your user without admin rights and adds `larpguess` and `larp` to PATH.

### Precompiled Linux and Termux

Download the file for your system from [Releases](https://github.com/nivalox/larpguess/releases): `linux-x86_64`, `linux-aarch64` (ARM) or `termux-aarch64` (most Android phones). Then run:

```sh
tar -xzf larpguess-*.tar.gz
cd larpguess-*/
./install.sh
larp v
```

## File names with spaces

Quote names that contain spaces or characters such as `( ) & ; ' $`:

```sh
larpguess hide "my message" "/storage/emulated/0/Music/Some Song @shorts.mp3"
```

Without an output name, the result is saved next to the cover as `name-hidden.ext`.
`hide` and `read` also rejoin an unquoted cover name with single spaces when no
output name is given. Quotes are still needed for repeated spaces and shell characters.

## Text, audio and video covers

```sh
larpguess hide -k pass "meet at 9" notes.txt out.txt   # .md works too
larpguess hide -k pass secret.bin song.mp3 out.mp3     # also m4a, mp4, m4v, mov
larpguess read -k pass out.mp3
```

`--public`, `--sign`, `--signature` and `--verify` work too. Payloads are limited to 65535 bytes.

These hide data from normal viewing and playback, not from someone inspecting the file:
`txt`/`md` use invisible Unicode characters (a hex view shows them, and some apps strip them);
the audio and video formats keep the data in a tag or box that players skip, and re-encoding removes it.
`-D`, `-e`, `-m` and `scan` are for image covers only.

Without `--public`, these formats always use `--larponly` sealing, so OutGuess
cannot read them. With a passphrase, `read` refuses public
payloads unless you add `--public`.

# LarpGuess command documentation

`larp` is a short name for `larpguess` in installed builds. Options may follow
the command word. Exit status is 0 on success and non-zero on errors.

## hide

Aliases: `h`, `embed`, `write`, `encode`

```
larpguess hide [options] <message> <cover> [output]
```

Hides `<message>` in `<cover>`. If `<message>` is not a file, the text itself is hidden. Without `[output]` the result is `cover-hidden.ext`. Text, audio and video covers take up to 65535 bytes and always use the LarpOnly format unless `--public` is given.

Useful options: `-k` passphrase, `-p` JPEG quality (75-100), `-e` error correction, `--sign`, `--signature`, `--public`, `--lo`.

New in 0.7.0: `--dry-run` checks that the message fits and writes nothing. `-` in place of the message reads standard input (`-d -` also works). `--wipe` reads the output back with the same key and only then overwrites and removes the cover (see clean below and `THREAT-MODEL.md`). It never deletes the hidden copy.

```sh
cat note.txt | larp h -k pass - cover.png out.png
larp h --dry-run -k pass secret.zip cover.png out.png
larp h --wipe -k pass secret.txt cover.png out.png
```

```sh
larp h -k pass "meet at 9" cover.jpg out.jpg
larp h -k pass secret.zip song.mp3 out.mp3
```

## read

Aliases: `r`, `extract`, `reveal`, `decode`, `show`

```
larpguess read [options] <file> [output]
```

Reads a hidden message. Without `[output]` it prints to the screen. Use the same key and `-e` setting as when hiding. With `--vf <pub>` only a valid signature from that key is accepted (exit status 3 otherwise).

```sh
larp r -k pass out.jpg
larp r -k pass out.mp3 secret.zip
```

## scan

Aliases: `s`, `check`, `probe`, `detect`

```
larpguess scan [options] <image>...
```

Tries each image with your key, with and without error correction, and reports `FOUND`, `MAYBE` or `none`. Images only; it cannot find messages hidden with another key.

```sh
larp s -k pass *.jpg
```

## menu

Aliases: `m`, `-M`, `--menu`, `--ui`

```
larpguess menu
```

Guided menu to embed, extract or show help. Needs a terminal. Running `larpguess` with no arguments also opens it.

```sh
larp m
```

## help

Aliases: `hp`, `-h`, `--help`, `--hp`

```
larpguess help
```

Prints all options and examples.

```sh
larp hp
```

## version

Aliases: `v`, `-V`, `--version`, `--ver`

```
larpguess version
```

Prints the version.

```sh
larp v
```

## keygen

Aliases: `kg`, `--keygen`, `--kg`

```
larpguess keygen <name>
```

Creates `<name>.key` (secret) and `<name>.pub` (share this). Never overwrites existing keys.

```sh
larp kg alice
```

## selftest

Aliases: `st`

```
larpguess selftest
```

Runs the built-in SHA-512 and Ed25519 known-answer tests.

```sh
larp st
```

## Classic mode

```sh
larpguess [options] [<input> [<output>]]
larpguess -k pass -d secret.txt cover.jpg out.jpg   # embed
larpguess -k pass -r out.jpg secret.out             # read
```

With no file names it filters PPM data from stdin to stdout.

## Options

| Option | Meaning |
| --- | --- |
| `-d <file>` `--data` | Embed this file |
| `-D <file>` `--data2` | Second file to embed |
| `-r` `--retrieve` | Extract a hidden message instead of embedding |
| `-k <key>` `--key` | Passphrase (or `$LARPGUESS_KEY`) |
| `-K <key>` `--key2` | Passphrase for the second message |
| `-e` / `-E` `--ecc` / `--ecc2` | Use error-correcting encoding (first / second message) |
| `-s <n>` / `-S <n>` `--start` / `--start2` | Initial iterator seed; without `-i` no search is done |
| `-i <n>` / `-I <n>` `--iterations` / `--iterations2` | Upper limit (max 65535) for the search for a good seed |
| `-x <n>` `--derive` | Number of derived keys to try for the second message |
| `-p <param>` `--param` | Parameter for the output handler (JPEG quality 75-100) |
| `-f` `--fourier` | Fourier transform the modified image |
| `-m` `--mark` | Mark pixels that were modified (to visualise changes) |
| `-t` `--stats` | Print statistics on redundant bit usage; repeat for more detail |
| `-F[+-]` `--no-foil` | Statistical steganalysis foiling; on by default, `-F-` / `--no-foil` turns it off |
| `--signature[=TEXT]` | Hide a stamp (default `larpguess`) next to the message (write `=TEXT`, no space) |
| `--sign <key file>` | Sign the hidden message with a secret key (Ed25519) |
| `--verify <pub file>` | When reading: only accept a valid signature by this key; with no `-k`, public payloads are read without a passphrase |
| `--public` | Hide the message as plain text that needs no passphrase (excludes `-k`/`-K`/`-D`); with `-r`, read only public payloads |
| `--larponly`, `--lo` | Hide in a format only LarpGuess reads; OutGuess cannot extract it. `-r` detects it. Excludes `--public`/`-D`/`-K`; adds 48 bytes |
| `-M` `--menu` | Interactive menu |
| `--color[=auto\|always\|never]`, `--no-color` | Color control |
| `-V` `--version` | Print version |
| `-h` `--help` | Print help |

## Short long options

Every long option also has a short form. `--extract` is the same as `--ret`.

| Option | Short form |
| --- | --- |
| `--help` | `--hp` |
| `--version` | `--ver` |
| `--menu` | `--ui` |
| `--color` | `--clr` |
| `--no-color` | `--nc` |
| `--data` | `--dat` |
| `--data2` | `--dat2` |
| `--retrieve` | `--ret` |
| `--key` | `--pw` |
| `--key2` | `--pw2` |
| `--ecc` | `--fix` |
| `--ecc2` | `--fix2` |
| `--start` | `--st` |
| `--start2` | `--st2` |
| `--iterations` | `--it` |
| `--iterations2` | `--it2` |
| `--param` | `--qual` |
| `--derive` | `--dx` |
| `--mark` | `--mk` |
| `--stats` | `--stat` |
| `--no-foil` | `--nf` |
| `--signature` | `--sg` |
| `--sign` | `--sn` |
| `--verify` | `--vf` |
| `--keygen` | `--kg` |
| `--public` | `--pub` |
| `--fourier` | `--ft` |
| `--larponly` | `--lo` |

## info

Aliases: `i`

```
larpguess info <file>...
```

Prints the format, size and capacity of a cover. For text, MP3 and MP4 covers it also says whether LarpGuess data is visible. For images it can't tell without the key, so use `scan -k KEY` or `read` for public messages. Unsupported formats are reported with the reason.

## clean

Aliases: `cl`, or the option `--clean`

```
larpguess clean <file>...
larpguess clean <file> -o <output>
```

Removes what LarpGuess hid in a cover. Each file is replaced with its cleaned copy. With one file, `-o <output>` (same format) writes the copy there and keeps the original. Symbolic links, hard-linked files (without `-o`) and non-regular files are refused.

- Text: removes the invisible characters LarpGuess uses. A cover with no data comes back unchanged.
- MP3: removes the APEv2 item. MP4, M4A, M4V, MOV: removes the trailing `free` boxes. Both come back byte for byte when the cover was clean before hiding.
- Images (PNG, JPEG, PPM, PNM): every bit LarpGuess could have used gets a random value. The picture changes by at most one level per sample for PNM and PNG. JPEG is re-encoded, as for hiding.

Clean does not keep a backup and does not remove data hidden by other tools. See `THREAT-MODEL.md`.

```sh
larp clean out.png              # replace in place
larp clean out.png -o clean.png  # keep out.png, write clean.png
larp clean *.png                 # clean each one
```

## fingerprint

Aliases: `fp`

`larpguess fingerprint <key.pub>` prints a public key's fingerprint, to compare with the one `keygen` showed its owner.

## --strong

`larp h --strong -k PASS message cover out` seals with Argon2id and ChaCha20-Poly1305. Only 0.7.0 and later can read it. Text, audio and video are read as usual; images need `--strong` or `--lo` on read. It needs 64 MiB of free memory and takes under a second on a desktop. See `THREAT-MODEL.md` for its limit on images.

## Public by default

Without `-k` or `LARPGUESS_KEY`, `hide` makes a public message (as `--public`). Add `-k PASS` to encrypt, or `--classic` for the old default-key format that OutGuess can read. `--help` checks GitHub for a newer version; `LARPGUESS_NO_UPDATE_CHECK=1` turns that off.

## Safety options

`--clean` (`--cln`), `--dry-run` (`--dr`), `--wipe` (`--wp`), `-o` (`--output`, `--out`, for clean only). The interactive menu has Info (4) and Clean (5).

## Showing where data sits (-m)

`larpguess -m image.png [out]` reads the hidden message and saves `image-marked.png`, with the colour samples that carry it at full brightness. Add `-k` for a private message. PNG, PPM and PNM only. With `hide`, `-m` brightens the pixels as they are used.

## update

Aliases: `up`

`larpguess update` compares your version with `version.txt` on GitHub. If GitHub is newer, it asks, downloads the release build for your device (Termux arm64, Linux x86_64 or arm64), checks that it runs and replaces the program. If there is no build for your device, or it can't be downloaded or run, it downloads the source instead and runs `setup.sh`, which needs the build tools. `--source` goes straight to the source. It needs `curl` and `tar`. Downloads use HTTPS; no signature or checksum is checked. `--yes` skips the question. On Windows it prints the download page.

## Cover formats

Images: PNG (16-bit is refused), JPEG, PPM, PNM. Text: `.txt`, `.md`. Audio and video: `.mp3`, `.m4a`, `.mp4`, `.m4v`, `.mov`.

Not supported: WebP (needs its own codec), HEIC, HEIF and AVIF (need HEVC or AV1 codecs), GIF (palette images cannot carry the data), BMP and TIFF (not written yet). Convert these to PNG first.

## Shell completion

Completion files are in `completions/`: `larpguess` and `larp` for bash (install in `bash-completion/completions`), `_larpguess` for zsh, and `larpguess.fish` for fish. The bash file is tested with simulated completion; the zsh and fish files are not yet tested.

## Helper programs

| Program | Alias | Does |
| --- | --- | --- |
| `larpguess-histogram` | `larp-histogram` | Prints a histogram of a raw bit dump |
| `seek_script` | `larp-seek` | Finds the `*.jpg` needing the fewest changes for the message in `/tmp/fortune` |

The helpers and their aliases are not included on Windows.

## Environment

`LARPGUESS_KEY` supplies the passphrase. `NO_COLOR` disables colors. `LARPGUESS_NO_HOLIDAY=1` turns off the holiday greeting.

## Holiday themes

For 3 days either side of New Year, Valentine's Day, Easter, Halloween, US Thanksgiving and Christmas, the banner and accent colors change. Christmas also swaps in the larpmas icon. Preview with `LARPGUESS_DATE=YYYY-MM-DD`. Turn them off with `LARPGUESS_NO_HOLIDAY=1`. The website accepts `?holiday=none`.

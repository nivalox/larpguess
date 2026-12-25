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

## Helper programs

| Program | Alias | Does |
| --- | --- | --- |
| `larpguess-histogram` | `larp-histogram` | Prints a histogram of a raw bit dump |
| `seek_script` | `larp-seek` | Finds the `*.jpg` needing the fewest changes for the message in `/tmp/fortune` |

The helpers and their aliases are not included on Windows.

## Environment

`LARPGUESS_KEY` supplies the passphrase. `NO_COLOR` disables colors.

## Holiday themes

For 3 days either side of New Year, Valentine's Day, Easter, Halloween, US Thanksgiving and Christmas, the banner and accent colors change. Christmas also swaps in the larpmas icon. Preview with `LARPGUESS_DATE=YYYY-MM-DD`.

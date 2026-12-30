# Threat model

This page says what LarpGuess protects, against whom, and what it does not
protect. It describes the code in version 0.7.0. It has not been audited.

## What LarpGuess is for

LarpGuess hides a message inside an ordinary file (an image, a text file, an
MP3 or an MP4) so that the file does not obviously carry anything. It can also
make the message readable only with a passphrase, and it can sign the message
so readers can check who wrote it.

It is not a disk encryption tool, an anonymity tool, or a way to protect a
cover file after it has been used. Nothing here protects the original cover
on your disk (see "The original cover" below).

## Who it is designed against

1. Someone who has the file and looks at it casually, for example by opening
   it, or by comparing it with the cover they expect.
2. Someone who runs automated steganalysis on images, looking for the small
   statistical changes that LSB embedding makes.
3. Someone with the file who tries to guess the passphrase offline.
4. Someone who changes the file to alter or damage the message.
5. Someone who pretends to be the author of a signed message.

It does not defend against an attacker who has the original cover to compare
against, who can see the keys in your environment or shell history, or who
controls the machine you run it on.

## How each mode protects the message

| Mode | Hidden from casual look | Secret | Tamper check | Author |
| --- | --- | --- | --- | --- |
| Images, `-k KEY` (the default format, compatible with OutGuess) | Yes, in low bits or coefficients | Weak: an RC4 stream keyed by MD5 of the passphrase. Short passphrases fall to offline guessing | None | Only with `--sign` |
| Images, `--classic` with no `-k` | Yes | No: the built-in key `Default key` is public, so anyone can read it | None | None |
| `--lo` (LarpOnly), any cover | Yes | Better: a per-message salt, a 16 MiB memory-hard mix per guess, and 100,000 SHA-512 rounds on the passphrase | HMAC-SHA512 tag (48 bytes per message) | Only with `--sign` |
| `--strong` | Yes | Best here: Argon2id (3 passes, 64 MiB, salted) and ChaCha20-Poly1305. On images see below | Poly1305 tag (32 bytes per message) | Only with `--sign` |
| `--public` | Yes, but readers need no passphrase | No. The scattering key is in the source code | CRC-32 against accidents only | With `--sign`, and only if the reader checks it with `--verify` |
| Text, MP3, MP4 covers (default: LarpOnly) | Invisible characters or a tag that players skip; a tool that looks for them finds the data | As `--lo` | Tag | As `--lo` |

Two points matter most:

- **Since 0.7.0, hiding without a passphrase makes a public message** that
  anyone with LarpGuess can read. It is not encrypted. Pass `-k` or set
  `LARPGUESS_KEY` for anything private. LarpGuess warns you each time.
- `--public` data is readable by anyone who has the program. Use it to publish
  messages whose authenticity matters, never ones that must stay private.

### What `--strong` does not improve

On images, the places that hold the bits are still chosen from the passphrase
by the older stretching (100,000 SHA-512 rounds, no salt, little memory), as
with `--lo`. Someone guessing passphrases against a stego image can test each
guess at that cheaper step first, so Argon2id adds much less there. Text, MP3
and MP4 covers have no bit positions, so every guess costs the full Argon2id.
A weak passphrase is weak in every mode.

The Argon2id and ChaCha20-Poly1305 code is part of LarpGuess. It matches an
independent library on thousands of inputs, but it has not been audited.

## Steganalysis

LSB changes in images can be detected by statistical tests, and tools exist
for that. The `-F` option (on by default) keeps the image's statistics close to
the original, which makes detection harder but does not make it impossible.
Smaller messages in larger covers leave fewer changes. Text, audio and video
covers are easy to test for: `larp info` finds the data, and so will any tool
that looks for zero-width characters or the tags LarpGuess uses.

## Things that destroy the message

- Re-encoding or resizing an image (uploading to a service, messaging apps,
  editing, changing the quality). JPEG covers lose data on every re-encode.
- Stripping invisible characters from a text file, or re-tagging, re-muxing or
  re-encoding audio and video.
- Opening and saving a file in an editor that normalises the file.

LarpGuess does not detect these changes, so check the message with `larp read`
after you send or convert a file.

## Size and visibility

Hidden data makes the cover bigger (text, audio and video) or changes its
pixels (images). Anyone who knows the original size, or has the original, can
see the difference. `larp info` shows whether a text, audio or video file holds
data without a key, but it cannot tell whether an image does.

## Cleaning: `--clean` and `larp clean`

`--clean` removes what LarpGuess hid, when you ask for it. What it removes:

- Text: every one of the four invisible characters LarpGuess uses (U+200B,
  U+2060, U+2062, U+2063), including any your text had for its own reasons
  (some scripts and web pages use U+200B). Files with NUL bytes are refused.
- MP3: the APEv2 item LarpGuess adds. MP4 family: the trailing `free` boxes
  LarpGuess adds. The rest of the file is copied byte for byte.
- Images: every bit that LarpGuess could have used is replaced with a random
  bit. The picture changes by at most one level per sample (PNM and PNG
  checked). JPEG covers are re-encoded, as they are for hiding.

What it does not do:

- It does not remove data hidden by other tools, or metadata that the cover
  carries, except what a re-encode drops.
- It does not keep a backup. Without `-o` it replaces the file.
- Re-saved images lose camera metadata. Palette PNGs come back as RGBA. JPEG
  is re-saved at quality 95 unless you give `-p`.
- For images it cannot tell which bits held data, so it replaces all of them,
  even if nothing was hidden. Use `larp info` and your own records first if
  that matters.

## Wiping the cover: `--wipe`

`--wipe` runs with `hide`. It writes the hidden copy, reads that copy back with
the same passphrase, and checks that it matches the message. Only then does it
overwrite the cover with random bytes and remove it. If the check fails, the
cover is kept and the program exits with an error. It refuses a cover that is a
symbolic link, the same file as the output, or any case where it can't read the
output back (no `-k`, `--public` or `--lo`, or options that change the layout).

`--wipe` has limits that matter for real secrecy:

- On SSDs, copy-on-write file systems (btrfs, ZFS, APFS), journaling file
  systems and some network drives, an overwrite may leave the old data in
  place. LarpGuess cannot reach those copies.
- Backups, snapshots, cloud sync, thumbnails and recently opened file lists
  may hold the original.
- If the cover has other names (hard links), the other names still reach the
  overwritten data.

## Dry runs, stdin and temporary files

`--dry-run` checks the message fits and writes nothing. `-` reads the message
from standard input. The message is copied to a temporary file in the system
temporary directory while it is used, and that file is removed when the
program exits. Use a private temporary directory if the message must not be
visible to other users on the machine.

## Network use

`--help`, `--version` and the menu download `version.txt` from the project on
GitHub with `curl`, to say when your copy is outdated. GitHub and your network
can see that request. Nothing about your files is sent. Set
`LARPGUESS_NO_UPDATE_CHECK=1` to turn it off. `larp update` downloads a release (a build or the source) and checks its Ed25519 signature
against the key built into the program before unpacking or running anything.
When GitHub Actions holds the secret key, someone who controls the repository
or your account can still get their own code signed. Signing by hand, with the
key off GitHub, protects against that.
No other command uses the
network.

## Operational advice

- Use a long passphrase, such as a random passphrase from a password manager or
  several random words.
- Keep the passphrase out of shell history and the process list: set
  `LARPGUESS_KEY` from a prompt, as in the usage guide.
- Prefer `--lo` when you don't need OutGuess compatibility: it is stronger
  than the classic image format.
- Verify every output with `larp read` before you delete anything. Use
  `--wipe` only with a cover you are sure you want gone.
- Keep signing keys (`.key` files) private. Share `.pub` files through a
  channel you trust, and check the fingerprint `larp keygen` prints.

## Reporting problems

If you find a way around these limits, open an issue on the project page.

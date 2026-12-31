# Source layout

    larpguess.c   main(): reads options, picks the job, runs hide/read/scan
    app.h         internal header: system includes and module headers
    larpguess.h   types shared with the carriers
    cli/          options, help, update check, argument names, menu, cmd_*
    core/         embed, extract, datacodec, payload, handlers, memory,
                  iterator, golay, fourier
    carriers/     pnm, jpg, png, blob (one format family each)
    crypto/       arc, md5 (classic format), larp, strong, sig, ed25519
    util/         compat (platform), ui (colors, prompts), files
    tools/        larpguess-histogram, seek_script
    jpeglib/      bundled, patched libjpeg 6b (see jpeglib/README.md)

Calls go downward: main -> cli -> core -> carriers, crypto -> util.
The next steps for this layout are in ../docs/REFACTOR.md.

## Adding a file

Add it to all three lists: `src/Makefile.am`, `windows/build-windows.cmd` and
`scripts/package.sh`. `tests/layout.sh` fails if you miss one. Give it a unique
file name (Windows puts all objects in one folder), and declare what other
files use in its `.h`.

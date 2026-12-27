# Refactoring plan

Rule for every pass: no change in behavior. Before starting, keep the current
binary. After, all tests pass, output files match the old binary byte for byte
(where they are not random), and messages match apart from temporary names.
One pass per change, so a regression points at one pass.

## Done

- **0.7.0, pass 1:** moved whole functions out of `larpguess.c` (3,187 lines).
- **0.7.1, pass 2:** key commands into `cli/cmd_keys.c`.
- **0.7.1, pass 3 (part):** spaced-name handling into `cli/args.c`. The rest of
  the argument rewriting is still in `main`.
- **0.7.1:** split the engine into `embed`, `extract` and `datacodec`, gave the
  menu its own file, and folded `io/`, `commands/` and `stego/` into `util/`,
  `cli/` and `core/`.

`larpguess.c` is still about 1,000 lines, nearly all of it `main`.

## Fits in one pass

| Pass | Work | Risk | Done when |
| --- | --- | --- | --- |
| 3 (rest) | Move the hide/read argument rewriting into `cli/args.c` | Low to medium: file names with spaces | Alias tests pass; add cases for spaced names first |

## Needs several passes

**Pass 4: one options struct (2 passes).** `main` holds about 40 local
variables, which is why its code can't move.
- 4a: declare `struct run_opts` and move the locals into it, a mechanical
  rename with no code moved. Compile with `-Wshadow`.
- 4b: move the `getopt` loop into `cli/options.c`, filling the struct, and the
  flag conflict checks into one `validate_options()`.

**Pass 5: split hide, read and scan (3 passes, needs 4).** This is the highest
risk, because it decides which format is written and which keys are tried.
- 5a: scan into `commands/cmd_scan.c`.
- 5b: read into `commands/cmd_read.c`.
- 5c: hide into `commands/cmd_hide.c`, with the signature, `--lo` and public
  framing as separate steps. Add byte-comparison cases for every flag pair
  before moving anything.

**Pass 6: engine state (2 passes).** The engine uses global counters and
`steg_foil`, which `jpg.c` and `pnm.c` also read.
- 6a: collect them in `struct steg_ctx`, still one global instance.
- 6b: pass the context as a parameter. This changes the carrier interface.

**Pass 7: a library (2 passes, needs 5 and 6).**
- 7a: library code returns errors instead of calling `exit()`.
- 7b: build `liblarpguess.a`, put text, audio and video behind the same handler
  interface as images, and add unit tests in `tests/unit`.

## Order

3, 4, 5, then 6 and 7. Grouping the tests into folders can happen any time. Stop after any pass; each leaves a working tree.
Do not reformat or rename during a move, and leave `jpeg-6b-steg/` alone.

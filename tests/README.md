# tests

Run all tests from the project root with `make check` or `./setup.sh -c`.
The list of tests is `TESTS` in `Makefile.am`.

`compat/` holds files made by older releases. Every build must still read them,
so do not regenerate them. `compat.sh` checks this.

`make_png_fixtures.py` recreates the PNG test images.

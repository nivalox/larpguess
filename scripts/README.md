# scripts

- `package.sh <platform>`: builds a release tarball and its SHA-256 file in
  `dist/`, for example `CC=clang scripts/package.sh linux-x86_64`.
- `install.sh`: ships inside the tarball and installs the ready-made binaries.
  It installs to `~/.local/bin`, or `$PREFIX/bin` if `PREFIX` is set.

A new source file must be added to `package.sh`, `src/Makefile.am` and
`windows/build-windows.cmd`.

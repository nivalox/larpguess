#!/bin/sh
# Builds a release tarball. Usage: CC=compiler LDFLAGS=... scripts/package.sh <platform>
# This file is under the same license as the LICENSE file.
set -eu
cd "$(dirname "$0")/.."
platform=${1:?platform name, e.g. linux-x86_64}
CC=${CC:-cc}
ver=$(tr -d ' \r\n' < version.txt)
name=larpguess-$ver-$platform
out=dist/$name
J=src/jpeg-6b-steg
rm -rf "$out"; mkdir -p "$out" dist/obj
printf '#define VERSION "%s"\n#define HAVE_MMAP 1\n' "$ver" > dist/obj/config.h
[ -f $J/jconfig.h ] || cp $J/jconfig.cfg $J/jconfig.h
# the same libjpeg files the Windows build uses
jpeg=$(grep '^set "JPEG=' windows/build-windows.cmd | grep -o '%JD%\\[a-z0-9]*\.c' | sed "s#.*\\\\#$J/#")
$CC -O2 -w -DHAVE_CONFIG_H -DHAVE_STDC_HEADERS -Idist/obj -Isrc -Isrc/carriers -Isrc/crypto \
    -Isrc/stego -Isrc/util -I$J src/larpguess.c src/crypto/arc.c src/crypto/md5.c \
    src/crypto/ed25519.c src/crypto/sig.c src/crypto/larp.c src/stego/golay.c \
    src/stego/iterator.c src/carriers/*.c src/util/ui.c src/util/compat.c $jpeg \
    ${LDFLAGS:-} -lm -o "$out/larpguess"
$CC -O2 -w -DHAVE_CONFIG_H -Idist/obj -Isrc -Isrc/carriers -Isrc/crypto -Isrc/stego -Isrc/util -I$J src/tools/histogram.c ${LDFLAGS:-} -lm -o "$out/larpguess-histogram"
cp src/tools/seek_script scripts/install.sh LICENSE LICENSE.outguess docs/LICENSE.golay README.md info/DOCUMENTATION.md info/CHANGELOG.md "$out/"
cp $J/README "$out/README.libjpeg"
tar -czf "dist/$name.tar.gz" -C dist "$name"
echo "dist/$name.tar.gz"

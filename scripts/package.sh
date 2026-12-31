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
J=src/jpeglib
rm -rf "$out"; mkdir -p "$out" dist/obj
printf '#define VERSION "%s"\n#define HAVE_MMAP 1\n' "$ver" > dist/obj/config.h
[ -f $J/jconfig.h ] || cp $J/jconfig.cfg $J/jconfig.h
# the same libjpeg files the Windows build uses
jpeg=$(grep '^set "JPEG=' windows/build-windows.cmd | grep -o '%JD%\\[a-z0-9]*\.c' | sed "s#.*\\\\#$J/#")
$CC -O2 -w -DHAVE_CONFIG_H -DHAVE_STDC_HEADERS -Idist/obj -Isrc -Isrc/carriers -Isrc/crypto \
    -Isrc/core -Isrc/util -I$J src/larpguess.c src/carriers/blob.c src/carriers/jpg.c src/carriers/png.c src/carriers/pnm.c src/cli/args.c src/cli/cmd_blob.c src/cli/cmd_clean.c src/cli/cmd_info.c src/cli/cmd_keys.c src/cli/cmd_wipe.c src/cli/help.c src/cli/menu.c src/cli/options.c src/cli/update.c src/core/datacodec.c src/core/embed.c src/core/extract.c src/core/golay.c src/core/handlers.c src/core/iterator.c src/core/memory.c src/core/payload.c src/crypto/arc.c src/crypto/ed25519.c src/crypto/larp.c src/crypto/md5.c src/crypto/sig.c src/crypto/strong.c src/util/compat.c src/util/files.c src/util/ui.c $jpeg ${LDFLAGS:-} \
    -lm -o "$out/larpguess"
$CC -O2 -w -DHAVE_CONFIG_H -Idist/obj -Isrc -Isrc/carriers -Isrc/crypto -Isrc/core -Isrc/util -I$J src/tools/histogram.c ${LDFLAGS:-} -lm -o "$out/larpguess-histogram"
cp src/tools/seek_script scripts/install.sh LICENSE LICENSE.outguess docs/vendor/LICENSE.golay README.md docs/DOCUMENTATION.md docs/CHANGELOG.md docs/THREAT-MODEL.md "$out/"
cp -R extras/completions "$out/"
cp version.txt "$out/"			# larp update checks it
cp $J/README "$out/README.libjpeg"
cp $J/README.md "$out/README.jpeglib.md"	# lists our changes to libjpeg
# same source and compiler -> same tarball: fixed order, owner and time
if tar --version 2>/dev/null | grep -q GNU; then
    epoch=${SOURCE_DATE_EPOCH:-$(git log -1 --format=%ct 2>/dev/null || echo 0)}
    tar --sort=name --mtime="@$epoch" --owner=0 --group=0 --numeric-owner \
        --mode='u+rwX,go+rX,go-w' -C dist -cf - "$name" | gzip -n > "dist/$name.tar.gz"
else
    tar -czf "dist/$name.tar.gz" -C dist "$name"
fi
# SHA-256 next to the tarball, in the format sha256sum -c reads
(cd dist && if command -v sha256sum >/dev/null 2>&1; then
    sha256sum "$name.tar.gz"; else shasum -a 256 "$name.tar.gz"; fi) > "dist/$name.tar.gz.sha256"
echo "dist/$name.tar.gz"

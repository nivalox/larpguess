#!/bin/sh
# every source file must be in all three build lists, or one platform breaks
T=${srcdir:-.}/..
fail=0
for f in $T/src/larpguess.c $T/src/cli/*.c $T/src/core/*.c $T/src/carriers/*.c \
    $T/src/crypto/*.c $T/src/util/ui.c $T/src/util/compat.c $T/src/util/files.c; do
	f=${f#$T/}
	case $f in src/core/fourier.c) continue ;; esac
	w=$(echo "$f" | sed 's#/#\\\\#g')
	grep -q "${f#src/}" $T/src/Makefile.am || { echo "FAIL $f not in src/Makefile.am"; fail=1; }
	grep -q "$w" $T/windows/build-windows.cmd || { echo "FAIL $f not in build-windows.cmd"; fail=1; }
	# package.sh lists files or takes a whole directory
	grep -Eq "$f|$(dirname $f)/\*\.c" $T/scripts/package.sh || { echo "FAIL $f not in package.sh"; fail=1; }
done
[ $fail -eq 0 ] && echo "layout: build lists agree"
exit $fail

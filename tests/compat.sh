#!/bin/sh
# Backwards compatibility. The files in compat/ were made by LarpGuess 0.6.8.5
# (the last release before --clean). This build must still read every one of
# them, and must still make byte-identical output where that is deterministic.
# (JPEG output is left out of the byte comparison: libjpeg output can differ
# between compilers, but the JPEG must still read.)
L=../src/larpguess
[ -x "$L" ] || L=./../src/larpguess
S=${srcdir:-.}
C=$S/compat
d=compat.tmp
K=compat-key
fail=0
rm -rf $d && mkdir $d || exit 1

# expect <label> <file> <args...>: the file must read back as message.txt
expect() {
	label=$1; file=$2; shift 2
	rm -f $d/out
	if ! $L "$@" -r $file $d/out >/dev/null 2>&1; then
		echo "FAIL $label: could not read the file"; fail=1; return
	fi
	if ! cmp -s $S/message.txt $d/out; then
		echo "FAIL $label: the message differs"; fail=1; return
	fi
	echo "ok   $label"
}

# same <label> <fixture> <cover> <args...>: a new embed must equal the old file
same() {
	label=$1; fixture=$2; cover=$3; shift 3
	out=$d/new.${cover##*.}	# the output needs the cover's extension: it picks the format
	rm -f $out
	if ! $L "$@" -d $S/message.txt $cover $out >/dev/null 2>&1; then
		echo "FAIL $label: embedding failed"; fail=1; return
	fi
	if ! cmp -s $fixture $out; then
		echo "FAIL $label: output changed from 0.6.8.5"; fail=1; return
	fi
	echo "ok   $label (byte-identical to 0.6.8.5)"
}

expect "0.6.8.5 PPM"          $C/classic.ppm -k $K
expect "0.6.8.5 PNG"          $C/classic.png -k $K
expect "0.6.8.5 JPEG"         $C/classic.jpg -k $K
expect "0.6.8.5 public PNG"   $C/public.png
expect "0.6.8.5 public text"  $C/public.txt
expect "0.6.8.5 sealed text"  $C/sealed.txt -k $K
expect "0.6.8.5 sealed MP3"   $C/sealed.mp3 -k $K
expect "0.6.8.5 sealed M4A"   $C/sealed.m4a -k $K
expect "0.6.8.5 --lo PNG"     $C/larponly.png -k $K --lo
expect "0.6.8.5 no-key PNG"   $C/nokey.png
same "0.6.8.5 no-key embed (--classic)" $C/nokey.png $S/test-gray.png --classic
expect "0.7.0 --strong text"  $C/strong.txt -k $K

same "0.6.8.5 PPM embed"         $C/classic.ppm $S/test.ppm -k $K
same "0.6.8.5 PNG embed"         $C/classic.png $S/test-gray.png -k $K
same "0.6.8.5 public PNG embed"  $C/public.png  $S/test-gray.png --public
same "0.6.8.5 public text embed" $C/public.txt  $C/cover.txt --public

rm -rf $d
[ $fail -eq 0 ] && echo "compat: all 0.6.8.5 files still work" || echo "compat: FAILED"
exit $fail

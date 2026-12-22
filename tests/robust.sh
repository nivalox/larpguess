#!/bin/bash
#
# Regression tests for crashes, data loss and silent corruption.
#
# This file is under the same license as larpguess.

L=$PWD/../src/larpguess
export NO_COLOR=1
unset LARPGUESS_KEY
fail() { echo "ERROR: $*"; rm -rf rob-*; exit 1; }
rm -rf rob-*
printf 'P6\n64 64\n255\n' > rob-flat.ppm
head -c 12288 /dev/zero | tr '\000' '\200' >> rob-flat.ppm
printf 'P5\n100 100\n255\n' > rob-gray.pnm
head -c 10000 test.ppm >> rob-gray.pnm

# run a command that must fail cleanly (an error status, not a signal)
refused() {
	"$@" >rob-log 2>&1
	rc=$?
	[ $rc -ne 0 ] && [ $rc -lt 126 ]
}

echo "== the version matches version.txt"
v=$(tr -d '\r\n' < ../version.txt)
$L --version | grep -qF "LarpGuess $v " || fail "--version is not $v (rebuild)"

echo "== --larponly"
for img in test.png test.jpg test.ppm; do
	ext=${img##*.}
	$L --larponly -k right -d message.txt $img rob-lo.$ext >/dev/null 2>&1 || fail "$img: larponly hide"
	$L -k right -r rob-lo.$ext rob-lo.out >/dev/null 2>&1 && cmp -s message.txt rob-lo.out || fail "$img: larponly read"
	refused $L --larponly -k wrong -r rob-lo.$ext rob-no || fail "$img: larponly wrong key"
	[ ! -e rob-no ] || fail "output written on failure"
done
refused $L --larponly --public -d message.txt test.png rob-o.png || fail "--larponly --public accepted"

echo "== the message comes back byte for byte, whatever the passphrase"
for img in test.png test.jpg test.ppm test-gray.png; do
	ext=${img##*.}
	for n in $(seq 1 60); do
		$L -k "key$n" -d message.txt $img rob-rt.$ext >/dev/null 2>&1 || fail "$img: hide key$n"
		$L -k "key$n" -r rob-rt.$ext rob-rt.out >/dev/null 2>&1 || fail "$img: read key$n"
		cmp -s message.txt rob-rt.out || fail "$img: key$n corrupted the message"
	done
done

echo "== a wrong passphrase never crashes"
$L -k right -d message.txt test.png rob-w.png >/dev/null 2>&1 || fail "hide"
for n in $(seq 1 60); do
	for ecc in "" -e; do
		$L $ecc -k "wrong$n" -r rob-w.png rob-w.out >/dev/null 2>&1
		[ $? -lt 126 ] || fail "wrong passphrase $n $ecc crashed"
	done
done

echo "== input and output files are safe"
cp test.png rob-same.png
$L -d message.txt rob-same.png rob-same.png >/dev/null 2>&1 || fail "in-place hide"
$L -r rob-same.png rob-same.out >/dev/null 2>&1 || fail "in-place read"
cmp -s message.txt rob-same.out || fail "in-place message differs"
cp rob-same.png rob-copy.png
refused $L -r rob-same.png rob-same.png || fail "extracted over the image"
cmp -s rob-copy.png rob-same.png || fail "image was modified"
echo precious > rob-keep
refused $L -r rob-nonexistent.png rob-keep || fail "missing input"
refused $L --public -r test.png rob-keep || fail "no public payload"
[ "$(cat rob-keep)" = precious ] || fail "a failed read destroyed an existing file"
if [ -c /dev/full ]; then
	for ext in ppm png jpg; do
		ln -sf /dev/full rob-full.$ext
		refused $L -d message.txt test.$ext rob-full.$ext || fail "$ext: full disk reported as success"
		[ -L rob-full.$ext ] || fail "$ext: removed something that is not a regular file"
	done
fi

echo "== messages that cannot be stored are refused"
: > rob-empty
refused $L -d rob-empty test.png rob-o.png || fail "empty message"
head -c 70000 /dev/zero > rob-big
printf 'P6\n800 800\n255\n' > rob-large.ppm
head -c 1920000 /dev/zero | tr '\000' 'x' >> rob-large.ppm
refused $L -d rob-big rob-large.ppm rob-o.ppm || fail "message over 64 KiB accepted"
refused $L -d message.txt -D message.txt test.png rob-o.png || fail "-D without -K accepted"
refused $L -d message.txt rob-flat.ppm rob-o.jpg || fail "image with no usable bits"
[ -e rob-o.png ] || [ -e rob-o.ppm ] || [ -e rob-o.jpg ] && fail "output written by a refused run"

echo "== second message with a very long passphrase"
K2=$(printf 'k%.0s' $(seq 200))
$L -k a -d message.txt -K "$K2" -D message.txt test.png rob-2.png >/dev/null 2>&1 || fail "hide"
$L -k "$K2" -r rob-2.png rob-2.out >/dev/null 2>&1 || fail "read second message"
cmp -s message.txt rob-2.out || fail "second message differs"

echo "== grayscale to JPEG, hide -d, ASCII PPM header"
$L -d message.txt rob-gray.pnm rob-g.jpg >/dev/null 2>&1 || fail "grayscale to JPEG"
$L -r rob-g.jpg rob-g.out >/dev/null 2>&1 && cmp -s message.txt rob-g.out || fail "grayscale JPEG round trip"
cp test.png rob-c.png
$L hide -d message.txt rob-c.png >/dev/null 2>&1 || fail "hide -d <cover>"
[ -f rob-c-hidden.png ] || fail "default output name"
printf 'P3 2 2 255 1 2 3 4 5 6 7 8 9 10 11 12' > rob-a.ppm
$L -r rob-a.ppm rob-a.out >rob-log 2>&1
grep -q "end of" rob-log && fail "valid ASCII PPM rejected"

echo "== untrusted image contents"
printf 'P6\n65536 65537\n255\nxxxx' > rob-huge.ppm
refused $L -r rob-huge.ppm rob-x || fail "oversized header"
# a trailer claiming a 255 byte stamp (the maximum is 200)
{ printf 'msg\001\377'; head -c 255 /dev/zero | tr '\000' 'A'; printf '\001\001LGS1'; } > rob-trailer
$L --public -d rob-trailer test.png rob-t.png >/dev/null 2>&1 || fail "hide forged trailer"
$L -r rob-t.png rob-t.out >rob-log 2>&1 || fail "read forged trailer"
grep -q "Stamp:" rob-log && fail "over-long stamp accepted"
$L --public --signature="$(printf 'x\033[31mred')" -d message.txt test.png rob-e.png >/dev/null 2>&1 || fail "hide"
$L -r rob-e.png rob-e.out 2>rob-log >/dev/null
grep -q "$(printf '\033')" rob-log && fail "stamp printed a terminal escape"

rm -rf rob-*
echo; echo "OK"

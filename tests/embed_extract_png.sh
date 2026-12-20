#!/bin/bash
#
# PNG carrier tests: every supported flavour (RGB, gray, alpha, palette,
# 4-bit, Adam7 interlaced), conversion to/from other formats, and rejection
# of 16-bit images. Fixtures come from make_png_fixtures.py.
#
# This file is under the same license as larpguess.

L=../src/larpguess
fail() { echo "ERROR: $*"; rm -f png-out.* png-msg.txt; exit 1; }

for f in test.png test-adam7.png test-gray.png test-alpha.png \
         test-graya.png test-palette.png test-gray4.png; do
	echo -e "\n== $f"
	$L -k "secret-key-001" -d message.txt $f png-out.png || fail "embed $f"
	[ "$(head -c 4 png-out.png | tail -c 3)" = "PNG" ] || fail "$f: output is not a PNG"
	$L -k "secret-key-001" -r png-out.png png-msg.txt || fail "extract $f"
	grep "inside of the image" png-msg.txt || fail "$f: message not recovered"
done

echo -e "\n== PPM -> PNG"
$L -k "secret-key-001" -d message.txt test.ppm png-out.png || fail "ppm to png"
$L -k "secret-key-001" -r png-out.png png-msg.txt || fail "extract ppm to png"
grep "inside of the image" png-msg.txt || fail "ppm to png: message not recovered"

echo -e "\n== PNG -> PPM"
$L -k "secret-key-001" -d message.txt test.png png-out.ppm || fail "png to ppm"
$L -k "secret-key-001" -r png-out.ppm png-msg.txt || fail "extract png to ppm"
grep "inside of the image" png-msg.txt || fail "png to ppm: message not recovered"

echo -e "\n== 16-bit is refused"
if $L -k "secret-key-001" -d message.txt test-16bit.png png-out.png; then
	fail "16-bit PNG should have been rejected"
fi

rm -f png-out.* png-msg.txt

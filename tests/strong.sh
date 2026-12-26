#!/bin/sh
# --strong (Argon2id + ChaCha20-Poly1305) on every kind of cover
L=../src/larpguess
[ -x "$L" ] || L=./../src/larpguess
S=${srcdir:-.}
d=strong.tmp
K=strong-key
fail=0
rm -rf $d && mkdir $d || exit 1
ok()  { echo "ok   $1"; }
bad() { echo "FAIL $1"; fail=1; }

printf 'a cover with a few spaces in it\n' > $d/c.txt
printf 'ID3\003\000\000\000\000\000\000audio' > $d/c.mp3
printf '\000\000\000\020ftypM4A \000\000\000\000' > $d/c.m4a
for c in $d/c.txt $d/c.mp3 $d/c.m4a $S/test-gray.png $S/test.ppm $S/test.jpg; do
	x=${c##*.}
	$L -k $K --strong -d $S/message.txt $c $d/h.$x >/dev/null 2>&1 || bad "hide $x"
	# images are found with --lo (or --strong), as for --lo
	case $x in png|ppm|jpg) f=--lo ;; *) f= ;; esac
	if $L -k $K $f -r $d/h.$x $d/out.$x >/dev/null 2>&1 && cmp -s $S/message.txt $d/out.$x; then
		ok "$x round trip"
	else
		bad "$x round trip"
	fi
	if $L -k wrong $f -r $d/h.$x $d/no.$x >/dev/null 2>&1; then bad "$x wrong key accepted"; else ok "$x wrong key refused"; fi
done
# one flipped payload byte must be rejected (the tag is at the end of the box)
size=$(wc -c < $d/h.m4a)
head -c $((size - 1)) $d/h.m4a > $d/t.m4a
tail -c 1 $d/h.m4a | tr '\000-\377' '\001-\377\000' >> $d/t.m4a
if $L -k $K -r $d/t.m4a $d/t.out >/dev/null 2>&1; then bad "tampered file accepted"; else ok "tampered file refused"; fi
# wipe verifies a --strong output
cp $d/c.txt $d/w.txt
if $L hide --wipe --strong -k $K $S/message.txt $d/w.txt $d/wo.txt >/dev/null 2>&1 && [ ! -e $d/w.txt ]; then ok "--wipe with --strong"; else bad "--wipe with --strong"; fi
$L selftest >/dev/null 2>&1 && ok selftest || bad selftest

rm -rf $d
[ $fail -eq 0 ] && echo "strong: all checks passed" || echo "strong: FAILED"
exit $fail

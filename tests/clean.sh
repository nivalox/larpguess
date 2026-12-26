#!/bin/sh
# --clean, info, --dry-run, `-` (stdin input), --wipe and the unsupported
# format message
L=../src/larpguess
[ -x "$L" ] || L=./../src/larpguess
S=${srcdir:-.}
d=clean.tmp
K=clean-key
fail=0
rm -rf $d && mkdir $d || exit 1

ok()  { echo "ok   $1"; }
bad() { echo "FAIL $1"; fail=1; }

# text, MP3 and MP4: clean(hide(cover)) is the cover again, byte for byte
printf 'the quick brown fox jumps over the lazy dog\nsecond line here\n' > $d/c.txt
printf 'ID3\003\000\000\000\000\000\000audio' > $d/c.mp3
printf '\000\000\000\020ftypM4A \000\000\000\000' > $d/c.m4a
for x in txt mp3 m4a; do
	$L -k $K -d $S/message.txt $d/c.$x $d/h.$x >/dev/null 2>&1 || bad "hide $x"
	$L --clean $d/h.$x -o $d/cl.$x >/dev/null 2>&1 || bad "--clean $x"
	if cmp -s $d/c.$x $d/cl.$x; then ok "--clean restores the $x cover"; else bad "--clean $x: not the original cover"; fi
	if $L -k $K -r $d/cl.$x $d/x >/dev/null 2>&1 && cmp -s $S/message.txt $d/x; then
		bad "$x still gives the message after --clean"
	else
		ok "$x gives no message after --clean"
	fi
done

# the verb form works in place, and a cover without data is left as it is
cp $d/h.txt $d/inplace.txt
$L clean $d/inplace.txt >/dev/null 2>&1 || bad "clean verb"
if cmp -s $d/c.txt $d/inplace.txt; then ok "clean VERB works in place"; else bad "clean verb in place"; fi
$L clean $d/c.txt -o $d/same.txt >/dev/null 2>&1 || bad "clean of a clean cover"
if cmp -s $d/c.txt $d/same.txt; then ok "a clean cover is copied unchanged"; else bad "clean changed a clean cover"; fi

# images: the message is gone, the picture keeps its size
cp $S/test-gray.png $d/img.png
$L -k $K -d $S/message.txt $d/img.png $d/s.png >/dev/null 2>&1 || bad "hide png"
$L --clean $d/s.png >/dev/null 2>&1 || bad "--clean png"
if $L -k $K -r $d/s.png $d/x >/dev/null 2>&1 && cmp -s $S/message.txt $d/x; then
	bad "png still gives the message after --clean"
else
	ok "png gives no message after --clean"
fi
if $L info $d/s.png | grep "PNG" >/dev/null; then ok "cleaned png is still a PNG"; else bad "cleaned png"; fi

# info: capacity for images, data check for text, audio and video
$L info $S/test-gray.png | grep "capacity" >/dev/null && ok "info shows image capacity" || bad "info image"
$L info $d/h.txt | grep "hidden.*bytes" >/dev/null && ok "info finds data in text" || bad "info text"
$L info $d/cl.txt | grep "none found" >/dev/null && ok "info finds none after clean" || bad "info clean"

# --dry-run: the message fits, nothing is written
rm -f $d/dry.png
if $L -k $K --dry-run -d $S/message.txt $S/test-gray.png $d/dry.png >/dev/null 2>&1 && [ ! -e $d/dry.png ]; then
	ok "--dry-run writes nothing"
else
	bad "--dry-run"
fi
head -c 20000 /dev/zero > $d/big.bin
if $L -k $K --dry-run -d $d/big.bin $S/test-gray.png $d/bigdry.png >/dev/null 2>&1 || [ -e $d/bigdry.png ]; then
	bad "--dry-run accepted a message that does not fit"
else
	ok "--dry-run refuses a message that does not fit"
fi

# `-` takes the message from standard input and gives the same file
$L -k $K -d $S/message.txt $S/test-gray.png $d/f.png >/dev/null 2>&1
$L hide -k $K - $S/test-gray.png $d/s2.png < $S/message.txt >/dev/null 2>&1
if cmp -s $d/f.png $d/s2.png; then ok "hide - (stdin) matches hide from a file"; else bad "stdin input"; fi

# unsupported formats say so
printf 'GIF89a' > $d/x.gif
if $L info $d/x.gif >/dev/null 2>$d/err; then
	bad "GIF was accepted"
else
	grep "unsupported format" $d/err >/dev/null && ok "GIF is refused with a reason" || bad "GIF message"
fi

# --wipe: the cover goes only after the output reads back
cp $S/test-gray.png $d/w.png
if $L hide --wipe -k $K $S/message.txt $d/w.png $d/wo.png >/dev/null 2>&1 && [ ! -e $d/w.png ]; then
	if $L -k $K -r $d/wo.png $d/wr >/dev/null 2>&1 && cmp -s $S/message.txt $d/wr; then
		ok "--wipe removes the cover, output reads back"
	else
		bad "--wipe output does not read back"
	fi
else
	bad "--wipe with -k"
fi
cp $S/test-gray.png $d/w2.png
if $L hide --wipe --classic $S/message.txt $d/w2.png $d/wo2.png >/dev/null 2>&1 || [ ! -e $d/w2.png ]; then
	bad "--wipe without a key was not refused"
else
	ok "--wipe without -k is refused, cover kept"
fi

# --wipe refuses a symbolic link as the cover and leaves the target alone
cp $S/test-gray.png $d/real.png
ln -s real.png $d/link.png
if $L hide --wipe -k $K $S/message.txt $d/link.png $d/lo.png >/dev/null 2>&1; then
	bad "--wipe followed a symbolic link"
elif [ -f $d/real.png ] && [ -L $d/link.png ]; then
	ok "--wipe refuses a symbolic link, target kept"
else
	bad "--wipe on a symbolic link"
fi

# regressions: ways --clean could destroy or miss data
# refuses <label> <file that must not change> <args...>
refuses() {
	label=$1; keep=$2; shift 2
	cp $keep $d/before
	if $L "$@" >/dev/null 2>&1; then bad "$label: accepted"
	elif cmp -s $keep $d/before; then ok "$label: refused, file unchanged"
	else bad "$label: file changed"; fi
}
cp $S/test-gray.png $d/one.png
cp $S/test.png $d/two.png
$L clean $d/one.png $d/two.png >/dev/null 2>&1
$L info $d/two.png | grep "3 channels" >/dev/null && ok "clean a b cleans each file" || bad "clean a b overwrote b"
refuses "hide with --clean" $d/two.png hide $d/one.png $d/two.png --clean
ln -s h.txt $d/l.txt
refuses "clean on a symlink" $d/h.txt clean $d/l.txt
printf 'ab\000\342\200\213cd' > $d/bin.txt
refuses "clean on a binary .txt" $d/bin.txt clean $d/bin.txt
refuses "-o with another format" $d/one.png clean $d/one.png -o $d/z.jpg
cp $d/h.txt $d/perm.txt
chmod 600 $d/perm.txt
$L clean $d/perm.txt >/dev/null 2>&1
ls -l $d/perm.txt | grep '^-rw-------' >/dev/null && ok "clean keeps permissions" || bad "clean changed permissions"
head -c 1406 /dev/zero > $d/max.bin
$L -k $K --dry-run -d $d/max.bin $S/test-gray.png $d/m.png >/dev/null 2>&1 && ok "info capacity fits" || bad "capacity"
$L info $S/test-gray.png | grep "about 1406 bytes" >/dev/null && ok "info reports real capacity" || bad "capacity text"
cp $S/test-gray.png $d/msg.png
cp $S/message.txt $d/msg.txt
refuses "--wipe with output = message" $d/msg.txt hide --wipe -k $K $d/msg.txt $d/msg.png $d/msg.txt
$L keygen $d/who >/dev/null 2>&1
$L fingerprint $d/who.pub | grep "^....-....-....-....$" >/dev/null && ok "fingerprint" || bad "fingerprint"

rm -rf $d
[ $fail -eq 0 ] && echo "clean: all checks passed" || echo "clean: FAILED"
exit $fail

#!/bin/sh
# txt / mp3 / mp4 round trips
L=../src/larpguess
[ -x "$L" ] || L=./../src/larpguess
S=${srcdir:-.}
d=blob.tmp
rm -rf $d && mkdir $d || exit 1
printf 'the quick brown fox jumps over the lazy dog\nsecond line here\n' > $d/c.txt
# minimal containers: enough structure for the carriers
printf 'ID3\003\000\000\000\000\000\000audio' > $d/c.mp3
printf '\000\000\000\020ftypM4A \000\000\000\000' > $d/c.m4a
cp $d/c.m4a $d/c.mp4
for x in txt mp3 m4a mp4; do
	$L -k pw -d $S/message.txt $d/c.$x $d/o.$x || exit 1
	$L -k pw -r $d/o.$x $d/out || exit 1
	cmp $S/message.txt $d/out || exit 1
	$L -k wrong -r $d/o.$x $d/bad && exit 1
	$L --public -d $S/message.txt $d/c.$x $d/p.$x || exit 1
	$L -r $d/p.$x $d/out || exit 1
	cmp $S/message.txt $d/out || exit 1
	# a public payload must not pass for a sealed one
	$L -k pw -r $d/p.$x $d/forged && exit 1
	LARPGUESS_KEY=pw $L -r $d/p.$x $d/forged && exit 1
done
rm -rf $d

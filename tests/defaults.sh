#!/bin/sh
# public is the default without a passphrase; the update notice in --help
L=../src/larpguess
[ -x "$L" ] || L=./../src/larpguess
S=${srcdir:-.}
d=defaults.tmp
fail=0
unset LARPGUESS_KEY LARPGUESS_NO_UPDATE_CHECK
rm -rf $d && mkdir $d $d/bin || exit 1
ok()  { echo "ok   $1"; }
bad() { echo "FAIL $1"; fail=1; }

printf 'a cover with some spaces\n' > $d/c.txt
for c in $d/c.txt $S/test-gray.png $S/test.jpg; do
	x=${c##*.}
	$L -d $S/message.txt $c $d/a.$x >$d/log 2>&1 || bad "hide $x"
	grep "public message" $d/log >/dev/null && ok "$x: says it is public" || bad "$x: no notice"
	$L --public -r $d/a.$x $d/o.$x >/dev/null 2>&1 && cmp -s $S/message.txt $d/o.$x && ok "$x: is a public payload" || bad "$x: not public"
	$L -r $d/a.$x $d/p.$x >/dev/null 2>&1 && cmp -s $S/message.txt $d/p.$x && ok "$x: reads without flags" || bad "$x: read"
	$L -k pw -d $S/message.txt $c $d/k.$x >/dev/null 2>&1
	$L --public -r $d/k.$x $d/q.$x >/dev/null 2>&1 && bad "$x: -k output is public" || ok "$x: -k stays private"
done
$L --strong -d $S/message.txt $d/c.txt $d/s.txt >/dev/null 2>&1 && bad "--strong without -k" || ok "--strong needs -k"

# a stand-in curl, so no network is used
cat > $d/bin/curl <<'EOF'
#!/bin/sh
while [ "$1" != "-o" ]; do shift; done
printf "$FAKE_VERSION" > "$2"
EOF
chmod +x $d/bin/curl
help() { FAKE_VERSION="$1" PATH="$PWD/$d/bin:$PATH" $L --help 2>&1; }
help '99.0.0\n' | head -1 | grep outdated >/dev/null && ok "newer version: warning on top" || bad "no warning"
for v in '0.0.1\n' "$(cat $S/../version.txt)" 'nonsense' '99\033[2J'; do
	help "$v" | grep outdated >/dev/null && bad "warned for '$v'" || ok "no warning for '$v'"
done
FAKE_VERSION='99.0' LARPGUESS_NO_UPDATE_CHECK=1 PATH="$PWD/$d/bin:$PATH" $L --help 2>&1 | grep outdated >/dev/null && bad "opt-out ignored" || ok "opt-out"

# -m <image>: paints where the data sits, and the copy still reads
cp $S/test-gray.png $d/pic.png
$L -d $S/message.txt $d/pic.png $d/h.png >/dev/null 2>&1
$L -m $d/h.png >/dev/null 2>&1 && [ -f $d/h-marked.png ] && ok "-m writes a marked copy" || bad "-m"
cmp -s $d/h.png $d/h-marked.png && bad "-m marked nothing" || ok "-m changes pixels"
$L -r $d/h-marked.png $d/m.out >/dev/null 2>&1 && cmp -s $S/message.txt $d/m.out && ok "marked copy still reads" || bad "marked copy"
$L -k pw -m $d/h.png $d/no.png >/dev/null 2>&1
$L -m $S/test.jpg $d/x.jpg >/dev/null 2>&1 && bad "-m accepted JPEG" || ok "-m explains JPEG"
$L -m $d/c.txt >/dev/null 2>&1 && bad "-m accepted text" || ok "-m refuses text"

# flags that can do nothing say so
says() {
	label=$1; want=$2; shift 2
	$L "$@" 2>&1 </dev/null | grep -- "$want" >/dev/null && ok "$label" || bad "$label"
}
says "one file, one flag" "To read it" -e $d/pic.png
says "-p on PNG" "JPEG quality" -p 90 -d $S/message.txt $d/pic.png $d/w1.png
says "-E without -D" "ignored without -D" -E -d $S/message.txt $d/pic.png $d/w2.png
says "--verify when hiding" "ignored when hiding" --verify x -d $S/message.txt $d/pic.png $d/w3.png
says "-d when reading" "ignored when reading" -d $S/message.txt -r $d/h.png $d/w4
says "bad number" "needs a number" -p abc -d $S/message.txt $d/pic.png $d/w5.png
says "-s on text stays public" "public message" -s 5 -d $S/message.txt $d/c.txt $d/w6.txt
$L -r $d/h.png 2>/dev/null | cmp -s - $S/message.txt && ok "-r with one file prints the message" || bad "-r one file"
says "nothing hidden" "no message found" -r $S/test.png

rm -rf $d
[ $fail -eq 0 ] && echo "defaults: all checks passed" || echo "defaults: FAILED"
exit $fail

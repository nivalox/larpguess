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
out= url=
while [ $# -gt 0 ]; do
	case $1 in -o) out=$2; shift ;; http*) url=$1 ;; esac
	shift
done
case $url in
*source*.sig) cp "$FAKE_TARBALL.sig" "$out" ;;
*.sig) cp "$FAKE_BIN.sig" "$out" ;;
*version.txt) printf "$FAKE_VERSION" > "$out" ;;
*source*) cp "$FAKE_TARBALL" "$out" ;;
*) cp "$FAKE_BIN" "$out" ;;
esac
EOF
chmod +x $d/bin/curl
help() { FAKE_VERSION="$1" PATH="$PWD/$d/bin:$PATH" $L --help 2>&1; }
help '99.0.0\n' | head -1 | grep outdated >/dev/null && ok "newer version: warning on top" || bad "no warning"
for v in '0.0.1\n' "$(cat $S/../version.txt)" 'nonsense' '99\033[2J'; do
	help "$v" | grep outdated >/dev/null && bad "warned for '$v'" || ok "no warning for '$v'"
done
FAKE_VERSION='99.0' LARPGUESS_NO_UPDATE_CHECK=1 PATH="$PWD/$d/bin:$PATH" $L --help 2>&1 | grep outdated >/dev/null && bad "opt-out ignored" || ok "opt-out"

# the version line says when it is outdated
ver() { FAKE_VERSION="$1" PATH="$PWD/$d/bin:$PATH" $L --version 2>&1; }
ver '99.0\n' | grep "LarpGuess .* (outdated: 99.0" >/dev/null && ok "--version says outdated" || bad "--version outdated"
ver '0.0.1\n' | grep outdated >/dev/null && bad "--version false warning" || ok "--version quiet when current"

# update: a stand-in GitHub serving a stand-in source tree
pack() {
	rm -rf $d/srv && mkdir -p $d/srv/larpguess-master
	echo "$1" > $d/srv/larpguess-master/version.txt
	printf '#!/bin/sh\necho "$@" > "$FAKE_LOG"\nexit ${FAKE_RC:-0}\n' > $d/srv/larpguess-master/setup.sh
	tar -czf $d/src.tar.gz -C $d/srv larpguess-master
}
# a stand-in ready-made build: $1 its version, $2 its selftest result
pkg() {
	rm -rf $d/bsrv && mkdir -p $d/bsrv/larpguess-new
	echo "$1" > $d/bsrv/larpguess-new/version.txt
	printf '#!/bin/sh\n# the new build\nexit %s\n' "$2" > $d/bsrv/larpguess-new/larpguess
	tar -czf $d/bin.tar.gz -C $d/bsrv larpguess-new
}
up() {
	rm -f $d/setup.args
	FAKE_VERSION="$1" FAKE_TARBALL="$PWD/$d/src.tar.gz" FAKE_BIN="$PWD/$d/bin.tar.gz" \
	    FAKE_LOG="$PWD/$d/setup.args" TMPDIR="$PWD/$d" PATH="$PWD/$d/bin:$PATH" \
	    $2 update $3 $4 </dev/null >$d/up.log 2>&1
}
fresh() { mkdir -p $d/pfx/bin && cp $L $d/pfx/bin/larpguess; }
P=$PWD/$d/pfx/bin/larpguess
unchanged() { [ ! -f $d/setup.args ] && cmp -s $L $P; }

# sign and verify files
$L keygen $d/rel >/dev/null 2>&1
$L keygen $d/other >/dev/null 2>&1
echo data > $d/f.bin
$L sign $d/f.bin $d/rel.key >/dev/null 2>&1 && $L verify $d/f.bin $d/rel.pub >/dev/null 2>&1 && ok "sign and verify" || bad "sign and verify"
$L verify $d/f.bin $d/other.pub >/dev/null 2>&1 && bad "wrong key accepted" || ok "verify refuses another key"
echo more >> $d/f.bin
$L verify $d/f.bin $d/rel.pub >/dev/null 2>&1 && bad "changed file accepted" || ok "verify refuses a changed file"

# an unsigned or wrongly signed download must never be installed or run
pack 99.0; pkg 99.0 0
$L sign $d/src.tar.gz $d/other.key >/dev/null 2>&1
$L sign $d/bin.tar.gz $d/other.key >/dev/null 2>&1
fresh
up 0.0.1 $P --yes; grep "up to date" $d/up.log >/dev/null && ok "update: already current" || bad "update current"
up 99.0 $P --yes && bad "wrong signature accepted (build)" || { unchanged && ok "update refuses a build it can't verify"; }
up 99.0 $P --source --yes && bad "wrong signature accepted (source)" || { unchanged && ok "update --source refuses unverified source"; }

# the rest needs the secret half of the key built into this copy
if [ -n "${LARPGUESS_TEST_KEY:-}" ]; then
	sign() { $L sign "$1" "$LARPGUESS_TEST_KEY" >/dev/null 2>&1; }
	sign $d/src.tar.gz; sign $d/bin.tar.gz
	up 99.0 $P && bad "update ran without asking" || { unchanged && ok "update: no terminal, no --yes, nothing done"; }
	up 99.0 $P --source --yes && grep -- "-p $PWD/$d/pfx\$" $d/setup.args >/dev/null && ok "update --source runs setup.sh for this install" || bad "update --source"
	up 99.0 $P --yes && grep "the new build" $P >/dev/null && [ -x $P ] && ok "update installs the ready-made build" || bad "update build"
	fresh; echo x >> $d/bin.tar.gz
	up 99.0 $P --yes && bad "changed build accepted" || { unchanged && ok "update refuses a changed build"; }
	pkg 99.0 1; sign $d/bin.tar.gz
	up 99.0 $P --yes && bad "broken build installed" || { unchanged && ok "a build that fails its self-test is not installed"; }
	pkg 0.0.1 0; sign $d/bin.tar.gz
	up 99.0 $P --yes && bad "update downgraded" || { unchanged && ok "update refuses an older signed build"; }
fi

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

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

rm -rf $d
[ $fail -eq 0 ] && echo "defaults: all checks passed" || echo "defaults: FAILED"
exit $fail

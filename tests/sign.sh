#!/bin/bash
#
# Hidden stamp (--signature) and built-in Ed25519 signing (--sign/--verify/
# keygen). Also checks that messages hidden without these options stay
# unsigned and extract unchanged.
#
# This file is under the same license as larpguess.

L=../src/larpguess
export NO_COLOR=1
fail() { echo "ERROR: $*"; rm -f sig-*; exit 1; }
rm -f sig-*

$L selftest || fail "crypto self-test"

$L keygen sig-alice >/dev/null || fail "keygen alice"
$L keygen sig-bob   >/dev/null || fail "keygen bob"
[ -f sig-alice.key ] && [ -f sig-alice.pub ] || fail "key files missing"
$L keygen sig-alice >/dev/null 2>&1 && fail "keygen overwrote an existing key"

for img in test.png test.jpg test.ppm; do
	ext=${img##*.}
	echo -e "\n== $img: stamp + signature"
	$L -k "secret-key-001" -d message.txt --signature=Alice --sign sig-alice.key \
		$img sig-out.$ext || fail "embed $img"
	$L -k "secret-key-001" -r sig-out.$ext sig-msg.txt 2> sig-err.txt || fail "extract $img"
	cmp message.txt sig-msg.txt || fail "$img: message changed by the trailer"
	grep -q "Stamp: Alice" sig-err.txt || fail "$img: stamp not shown"
	grep -q "Signature valid" sig-err.txt || fail "$img: signature not reported valid"

	$L -k "secret-key-001" --verify sig-alice.pub -r sig-out.$ext sig-msg.txt \
		2>/dev/null || fail "$img: verify with the right key"
	rm -f sig-msg.txt
	$L -k "secret-key-001" --verify sig-bob.pub -r sig-out.$ext sig-msg.txt \
		2>/dev/null && fail "$img: wrong key accepted"
	[ -e sig-msg.txt ] && fail "$img: message written despite failed verification"
done

echo -e "\n== stamp only, default text"
$L -k "secret-key-001" --signature test.png sig-st.png >/dev/null 2>&1 || fail "stamp only"
$L -k "secret-key-001" -r sig-st.png sig-msg.txt 2> sig-err.txt || fail "extract stamp"
grep -q "Stamp: larpguess" sig-err.txt || fail "default stamp missing"
[ ! -s sig-msg.txt ] || fail "stamp-only message should be empty"

echo -e "\n== unsigned message stays unsigned"
$L -k "secret-key-001" -d message.txt test.png sig-plain.png >/dev/null 2>&1 || fail "plain embed"
$L -k "secret-key-001" -r sig-plain.png sig-msg.txt 2> sig-err.txt || fail "plain extract"
cmp message.txt sig-msg.txt || fail "plain message changed"
grep -qE "Stamp|Signature" sig-err.txt && fail "plain message reported a signature"
$L -k "secret-key-001" --verify sig-alice.pub -r sig-plain.png sig-msg2.txt \
	2>/dev/null && fail "--verify accepted an unsigned message"

echo -e "\n== error-correcting + scan"
$L -e -k "secret-key-001" -d message.txt --sign sig-alice.key test.png sig-ecc.png \
	>/dev/null 2>&1 || fail "ecc embed"
$L -e -k "secret-key-001" --verify sig-alice.pub -r sig-ecc.png sig-msg.txt \
	2>/dev/null || fail "ecc verify"
$L scan -k "secret-key-001" sig-out.png 2>&1 | grep -q FOUND || fail "scan"

echo -e "\n== bad key files"
echo garbage > sig-bad.key
$L -k "secret-key-001" -d message.txt --sign sig-bad.key test.png sig-x.png \
	>/dev/null 2>&1 && fail "garbage secret key accepted"
$L -k "secret-key-001" -d message.txt --sign sig-alice.pub test.png sig-x.png \
	>/dev/null 2>&1 && fail "public key accepted for signing"

rm -f sig-*
echo; echo "OK"

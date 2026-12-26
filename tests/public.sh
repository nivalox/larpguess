#!/bin/bash
#
# Public payloads (--public): a plain text message that needs no passphrase,
# optionally signed, and checked against an external public key (--verify).
# Also checks that encrypted (-k) and unsigned messages are not affected.
#
# This file is under the same license as larpguess.

L=../src/larpguess
export NO_COLOR=1
unset LARPGUESS_KEY
fail() { echo "ERROR: $*"; rm -f pub-*; exit 1; }
rm -f pub-*

$L selftest || fail "crypto/public-frame self-test"

$L keygen pub-alice >/dev/null || fail "keygen alice"
$L keygen pub-bob   >/dev/null || fail "keygen bob"

for img in test.png test.jpg test.ppm test.pnm; do
	ext=${img##*.}
	out=pub-out.$ext
	echo -e "\n== $img: signed public message, no passphrase anywhere"
	$L --public --sign pub-alice.key --signature="THE NUL ORDER" \
		-d message.txt $img $out 2> pub-err.txt || fail "$img: hide"
	grep -q "Payload: public" pub-err.txt || fail "$img: hide did not announce a public payload"

	# the spec example: no -k, --verify only
	rm -f pub-msg.txt
	$L --verify pub-alice.pub -r $out pub-msg.txt 2> pub-err.txt \
		|| fail "$img: extract with --verify and no -k"
	cmp message.txt pub-msg.txt || fail "$img: extracted message differs"
	grep -q "Payload: public" pub-err.txt || fail "$img: payload type not reported"
	grep -q "Stamp: THE NUL ORDER" pub-err.txt || fail "$img: stamp not shown"
	grep -q "Signature valid.*matches pub-alice.pub" pub-err.txt \
		|| fail "$img: pinned signature not reported valid"

	# explicit --public reads only public payloads, same result
	rm -f pub-msg.txt
	$L --public --verify pub-alice.pub -r $out pub-msg.txt 2>/dev/null \
		|| fail "$img: --public --verify read"
	cmp message.txt pub-msg.txt || fail "$img: --public read differs"

	# no --verify: the message is readable, but the author is NOT verified
	rm -f pub-msg.txt
	$L -r $out pub-msg.txt 2> pub-err.txt || fail "$img: plain read of a public message"
	cmp message.txt pub-msg.txt || fail "$img: plain read differs"
	grep -q "author NOT verified" pub-err.txt \
		|| fail "$img: embedded key was presented as proof of identity"
	grep -q "Signature valid" pub-err.txt \
		&& fail "$img: unpinned public signature reported as valid"

	# wrong key: rejected, nothing written
	rm -f pub-msg.txt
	$L --verify pub-bob.pub -r $out pub-msg.txt 2> pub-err.txt
	[ $? -eq 3 ] || fail "$img: wrong key not rejected with exit 3"
	grep -q "Signature valid" pub-err.txt && fail "$img: wrong key reported valid"
	[ -e pub-msg.txt ] && fail "$img: message written despite failed verification"

	# a secret key file is not a public key file, and vice versa
	$L --verify pub-alice.key -r $out pub-msg.txt >/dev/null 2>&1 \
		&& fail "$img: secret key accepted for --verify"
	[ -e pub-msg.txt ] && fail "$img: output left behind (secret key as --verify)"

	# a passphrase does not open a public payload, and is not needed
	rm -f pub-msg.txt
	$L -k "some passphrase" -r $out pub-msg.txt >/dev/null 2>&1
	if [ -s pub-msg.txt ] && cmp -s message.txt pub-msg.txt; then
		fail "$img: public message came out through the passphrase path"
	fi
	rm -f pub-msg.txt
	LARPGUESS_KEY=pw $L --public --verify pub-alice.pub -r $out pub-msg.txt \
		>/dev/null 2>&1 || fail "$img: --public must ignore \$LARPGUESS_KEY"
	cmp message.txt pub-msg.txt || fail "$img: --public + env key differs"
done

echo -e "\n== unsigned public message"
$L --public -d message.txt test.png pub-un.png 2> pub-err.txt || fail "unsigned hide"
grep -q "unsigned" pub-err.txt || fail "hide did not warn about an unsigned public payload"
$L -r pub-un.png pub-msg.txt 2> pub-err.txt || fail "unsigned read"
cmp message.txt pub-msg.txt || fail "unsigned message changed"
grep -q "unsigned" pub-err.txt || fail "read did not say the public message is unsigned"
grep -q "Signature" pub-err.txt && fail "unsigned message reported a signature"
rm -f pub-msg.txt
$L --verify pub-alice.pub -r pub-un.png pub-msg.txt >/dev/null 2>&1
[ $? -eq 3 ] || fail "--verify accepted an unsigned public message"
[ -e pub-msg.txt ] && fail "unsigned message written despite --verify"

echo -e "\n== stamp only, public"
$L --public --signature=Alice -d message.txt test.png pub-st.png >/dev/null 2>&1 \
	|| fail "public stamp hide"
$L -r pub-st.png pub-msg.txt 2> pub-err.txt || fail "public stamp read"
cmp message.txt pub-msg.txt || fail "public stamp message changed"
grep -q "Stamp: Alice" pub-err.txt || fail "public stamp not shown"
grep -q "Signature valid" pub-err.txt && fail "a stamp is not a signature"

echo -e "\n== error correcting public message"
$L -e --public --sign pub-alice.key -d message.txt test.png pub-ecc.png \
	>/dev/null 2>&1 || fail "ecc hide"
rm -f pub-msg.txt
$L -e --verify pub-alice.pub -r pub-ecc.png pub-msg.txt 2>/dev/null || fail "ecc read"
cmp message.txt pub-msg.txt || fail "ecc message differs"
rm -f pub-msg.txt
$L --public -r pub-ecc.png pub-msg.txt >/dev/null 2>&1 \
	&& fail "ecc payload read without -e"
[ -e pub-msg.txt ] && fail "output left behind after failed ecc read"

echo -e "\n== option conflicts"
$L --public -k secret -d message.txt test.png pub-x.png >/dev/null 2>&1 \
	&& fail "--public with -k accepted"
$L --public -K secret -D message.txt -d message.txt test.png pub-x.png >/dev/null 2>&1 \
	&& fail "--public with -K/-D accepted"
$L --public -k secret -r pub-out.png pub-x.txt >/dev/null 2>&1 \
	&& fail "--public -r with -k accepted"
[ -e pub-x.png ] && fail "output created by a rejected command line"
$L --public test.png pub-x.png >/dev/null 2>&1 && fail "--public without a message accepted"
head -c 65528 /dev/zero > pub-big.txt
$L --public -d pub-big.txt test.png pub-x.png 2> pub-err.txt >/dev/null \
	&& fail "oversized public message accepted"
grep -q 65535 pub-err.txt || fail "oversized message: no size error"

echo -e "\n== not a public payload"
$L --public -r test.png pub-x.txt >/dev/null 2>&1 && fail "--public -r on a plain cover"
[ -e pub-x.txt ] && fail "output left behind (plain cover)"
$L -k "pass phrase" -d message.txt test.png pub-priv.png >/dev/null 2>&1 || fail "private hide"
$L --public -r pub-priv.png pub-x.txt >/dev/null 2>&1 && fail "--public read an encrypted payload"
[ -e pub-x.txt ] && fail "output left behind (encrypted payload)"
$L --public -r pub-nonexistent.png pub-x.txt >/dev/null 2>&1 && fail "missing input accepted"

echo -e "\n== existing encrypted and unsigned workflows"
for img in test.png test.jpg test.ppm test.pnm; do
	ext=${img##*.}
	$L -k "pass phrase" -d message.txt $img pub-enc.$ext >/dev/null 2>&1 || fail "$img: private hide"
	$L -k "pass phrase" -r pub-enc.$ext pub-msg.txt 2> pub-err.txt || fail "$img: private read"
	cmp message.txt pub-msg.txt || fail "$img: private message changed"
	grep -q "Payload" pub-err.txt && fail "$img: private message reported as a public payload"
	# no key at all: the classic default key still works (public lookup runs first)
	$L --classic -d message.txt $img pub-def.$ext >/dev/null 2>&1 || fail "$img: default-key hide"
	$L -r pub-def.$ext pub-msg.txt 2> pub-err.txt || fail "$img: default-key read"
	cmp message.txt pub-msg.txt || fail "$img: default-key message changed"
	grep -q "Payload" pub-err.txt && fail "$img: default-key message reported as public"
	# a signed default-key message is still verifiable without -k
	$L --classic --sign pub-alice.key -d message.txt $img pub-defs.$ext >/dev/null 2>&1 || fail "$img: default-key signed hide"
	$L --verify pub-alice.pub -r pub-defs.$ext pub-msg.txt 2> pub-err.txt \
		|| fail "$img: default-key signed read"
	cmp message.txt pub-msg.txt || fail "$img: default-key signed message changed"
	grep -q "Payload" pub-err.txt && fail "$img: default-key signed message reported as public"
	# the passphrase decides: a wrong one never yields the message
	rm -f pub-msg.txt
	$L -k "wrong" -r pub-enc.$ext pub-msg.txt >/dev/null 2>&1
	if [ -s pub-msg.txt ] && cmp -s message.txt pub-msg.txt; then
		fail "$img: wrong passphrase produced the message"
	fi
done
# an encrypted signed message with --verify behaves as before
$L -k "pass phrase" --sign pub-alice.key -d message.txt test.png pub-encs.png >/dev/null 2>&1 \
	|| fail "encrypted signed hide"
$L -k "pass phrase" --verify pub-alice.pub -r pub-encs.png pub-msg.txt 2> pub-err.txt \
	|| fail "encrypted signed read"
grep -q "Signature valid" pub-err.txt || fail "encrypted signed message not reported valid"
$L -k "pass phrase" --verify pub-bob.pub -r pub-encs.png pub-msg2.txt >/dev/null 2>&1 \
	&& fail "encrypted signed message accepted with the wrong key"

echo -e "\n== the public lookup never crashes on images that hold something else"
# every one of these must end with a plain "no public payload" (exit 1)
for img in test.png test.jpg test.ppm test.pnm test-gray.png test-16bit.png \
		test-palette.png test-graya.png test-alpha.png test-gray4.png \
		test-adam7.png; do
	$L --public -r $img pub-x.txt >/dev/null 2>&1
	[ $? -eq 1 ] || fail "$img: public lookup on a plain cover did not exit with 1"
done
for img in test.png test.jpg test.ppm; do
	ext=${img##*.}
	for n in 1 2 3 4 5 6 7 8 9 10 11 12; do
		for ecc in "" "-e"; do
			$L $ecc -k "key number $n" -d message.txt $img pub-k.$ext >/dev/null 2>&1 \
				|| fail "$img: hide with key $n"
			$L $ecc --public -r pub-k.$ext pub-x.txt >/dev/null 2>&1
			[ $? -eq 1 ] || fail "$img: public lookup on an encrypted image (key $n $ecc) did not exit with 1"
		done
	done
done
[ -e pub-x.txt ] && fail "output left behind by a failed public lookup"

echo -e "\n== scan finds public messages too"
$L scan pub-out.png 2>&1 | grep -q FOUND || fail "scan did not find a public message"

echo -e "\n== modified images are never accepted with different content"
if command -v python3 >/dev/null 2>&1; then
	$L --public --sign pub-alice.key -d message.txt test.ppm pub-t.ppm >/dev/null 2>&1 \
		|| fail "tamper: hide"
	python3 - "$L" pub-t.ppm message.txt pub-alice.pub <<'PY' || fail "tamper sweep"
import os, subprocess, sys

L, img, msgfile, pub = sys.argv[1:5]
good = open(msgfile, "rb").read()
data = bytearray(open(img, "rb").read())

# find the start of the pixel data of the P6 file (skip comments)
pos, fields = 2, []
while len(fields) < 3:
    while data[pos:pos+1].isspace():
        pos += 1
    if data[pos:pos+1] == b"#":
        while data[pos:pos+1] != b"\n":
            pos += 1
        continue
    end = pos
    while not data[end:end+1].isspace():
        end += 1
    fields.append(int(data[pos:end]))
    pos = end
pix = pos + 1

stats = {"same": 0, "rejected": 0, "damaged": 0}
for k in range(pix, len(data), 37):
    t = bytearray(data)
    t[k] ^= 1
    open("pub-tt.ppm", "wb").write(t)
    for f in ("pub-tt.txt",):
        if os.path.exists(f):
            os.remove(f)
    r = subprocess.run([L, "--verify", pub, "-r", "pub-tt.ppm", "pub-tt.txt"],
                       capture_output=True)
    err = r.stderr.decode("latin-1")
    if r.returncode == 0:
        # accepted: it must be exactly the original, with a valid signature
        if open("pub-tt.txt", "rb").read() != good or "Signature valid" not in err:
            sys.exit("accepted a modified image with different content (byte %d)" % k)
        stats["same"] += 1
    else:
        if os.path.exists("pub-tt.txt"):
            sys.exit("output written although extraction failed (byte %d)" % k)
        stats["rejected"] += 1
        if "damaged public payload" in err:
            stats["damaged"] += 1
if stats["damaged"] < 1:
    sys.exit("never hit the damaged-payload path: %r" % stats)
print("tamper sweep:", stats)
PY
else
	echo "SKIP: python3 not found (image tamper sweep)"
fi

rm -f pub-*
echo; echo "OK"

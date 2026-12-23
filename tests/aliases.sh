#!/bin/bash

# Tests the friendly command words (hide / read / scan) and .jpeg handling.
# This file is under the same license as larpguess.

L=../src/larpguess
fail() { echo "ERROR: $*"; rm -f alias-*; exit 1; }

cp test.jpg alias-cover.jpeg
echo "alias test message" > alias-msg.txt

# hide with a file as the message, automatic output name
$L hide -e -k "alias-key" alias-msg.txt alias-cover.jpeg || fail "hide (file)"
[ -f alias-cover-hidden.jpeg ] || fail "default output name not created"

# read to a file, and to the screen
$L read -e -k "alias-key" alias-cover-hidden.jpeg alias-out.txt || fail "read (file)"
grep "alias test message" alias-out.txt >/dev/null || fail "read (file) content"
$L read -e -k "alias-key" alias-cover-hidden.jpeg 2>/dev/null | grep "alias test message" >/dev/null \
    || fail "read (stdout) content"

# hide literal text
$L hide -e -k "alias-key" "meet at nine" alias-cover.jpeg alias-text.jpg || fail "hide (text)"
$L read -e -k "alias-key" alias-text.jpg 2>/dev/null | grep "meet at nine" >/dev/null || fail "read literal text"

# a wrong key must not leave an empty output file behind
$L read -k "wrong" alias-text.jpg alias-bad.txt 2>/dev/null
[ -e alias-bad.txt ] && fail "output file left behind after failed read"

# scan: found with the right key, not with a wrong one
$L scan -k "alias-key" alias-text.jpg 2>&1 | grep FOUND >/dev/null || fail "scan did not find message"
$L scan -k "other-key" alias-text.jpg >/dev/null 2>&1 && fail "scan found message with wrong key"

# classic options still work, with a .jpeg input
$L -e -k "alias-key" -d alias-msg.txt alias-cover.jpeg alias-classic.jpg 2>/dev/null || fail "classic embed"

# short command words
$L h -k "alias-key" "short form" alias-cover.jpeg alias-short.jpg || fail "h"
$L r -k "alias-key" alias-short.jpg 2>/dev/null | grep "short form" >/dev/null || fail "r"
$L s -k "alias-key" alias-short.jpg 2>&1 | grep FOUND >/dev/null || fail "s"
$L v >/dev/null 2>&1 || fail "v"

rm -f alias-*
exit 0

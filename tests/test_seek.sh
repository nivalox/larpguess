#!/bin/bash

# Copyright 2021 Joao Eriberto Mota Filho <eriberto@eriberto.pro.br>
#
# This file is under BSD-3-Clause license.
#
# This is a test for the seek_script

export MESSAGE="$PWD/seek-message.txt"
export LARPGUESS="$PWD/../src/larpguess"
echo "This is my test" > "$MESSAGE"

out=$(../src/tools/seek_script) || { echo ERROR; exit 1; }
echo "$out" | grep "Best data object was test" || { echo "ERROR: nothing was embedded"; exit 1; }
rm -f "$MESSAGE" out.jpg

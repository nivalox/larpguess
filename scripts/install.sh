#!/bin/sh
# Installs a precompiled LarpGuess. Override the location with PREFIX=/some/dir
set -eu
cd "$(dirname "$0")"
# Termux sets PREFIX itself, which is the right place there
bin=${PREFIX:-$HOME/.local}/bin
mkdir -p "$bin"
for f in larpguess larpguess-histogram seek_script; do
    cp "$f" "$bin/$f"
    chmod 755 "$bin/$f"
done
ln -sf larpguess "$bin/larp"
ln -sf larpguess-histogram "$bin/larp-histogram"
ln -sf seek_script "$bin/larp-seek"
echo "Installed to $bin (commands: larpguess, larp)"
case ":$PATH:" in *":$bin:"*) ;; *) echo "Add $bin to your PATH" ;; esac

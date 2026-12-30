#!/bin/sh
# Make the release signing key, once. The secret stays outside the repository;
# the public key is written into src/cli/release_key.h for you to commit.
set -eu
cd "$(dirname "$0")/.."
larp=${LARP:-larp}
dir=${1:-$HOME/larpguess-release-key}
[ -e "$dir/release.key" ] && { echo "a key already exists in $dir; not replacing it" >&2; exit 1; }
umask 077
mkdir -p "$dir"
"$larp" keygen "$dir/release"
hex=$(sed -n 2p "$dir/release.pub")
[ ${#hex} -eq 64 ] || { echo "unexpected public key file" >&2; exit 1; }
sed "s/^#define LARP_RELEASE_KEY \".*\"/#define LARP_RELEASE_KEY \"$hex\"/" \
    src/cli/release_key.h > src/cli/release_key.h.new
mv src/cli/release_key.h.new src/cli/release_key.h
cat <<END

Public key written to src/cli/release_key.h: commit that file.
Secret key: $dir/release.key  (back it up; never commit it)

To let GitHub sign releases:
  gh secret set LARPGUESS_SIGNING_KEY --env release < "$dir/release.key"
END

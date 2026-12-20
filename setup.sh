#!/bin/sh
# setup.sh - one-step build and install helper for LarpGuess
#
# Replaces the old autogen.sh. It runs autoreconf, configure and make, can run
# the test-suite, and can install larpguess as a real terminal command.
#
# Originally autogen.sh, Copyright 2016-2021 Joao Eriberto Mota Filho
# <eriberto@eriberto.pro.br>. This file is under BSD-3-Clause license.
#
# Redistribution and use in source and binary forms, with or without
# modification, are permitted provided that the following conditions
# are met:
# 1. Redistributions of source code must retain the above copyright
#    notice, this list of conditions and the following disclaimer.
# 2. Redistributions in binary form must reproduce the above copyright
#    notice, this list of conditions and the following disclaimer in the
#    documentation and/or other materials provided with the distribution.
# 3. Neither the name of the authors nor the names of its contributors
#    may be used to endorse or promote products derived from this software
#    without specific prior written permission.
#
# THIS SOFTWARE IS PROVIDED BY THE REGENTS AND CONTRIBUTORS ``AS IS'' AND
# ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
# IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
# ARE DISCLAIMED.  IN NO EVENT SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE
# FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
# DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
# OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
# HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
# LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
# OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
# SUCH DAMAGE.

# ---------------------------------------------------------------------------
# This script needs bash. If it was started with sh (or dash, ash, ...),
# hand over to bash transparently. This part must stay POSIX sh compatible.
# ---------------------------------------------------------------------------
if [ -z "${BASH_VERSION:-}" ]; then
    if command -v bash >/dev/null 2>&1; then
        exec bash "$0" "$@"
    fi
    echo "setup.sh: bash is required but was not found in PATH." >&2
    echo "          Termux: pkg install bash   Debian/Ubuntu: apt install bash" >&2
    exit 1
fi

set -o pipefail

# ------------------------------- helpers ------------------------------------

SCRIPT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd) || exit 1
cd "$SCRIPT_DIR" || exit 1

LOG_FILE="$SCRIPT_DIR/setup.log"
PREFIX_FILE="$SCRIPT_DIR/.larpguess-prefix"

if [ -t 1 ] && [ -z "${NO_COLOR:-}" ]; then
    C_B=$'\033[1m'; C_D=$'\033[2m'; C_R=$'\033[31m'; C_G=$'\033[32m'
    C_Y=$'\033[33m'; C_C=$'\033[36m'; C_0=$'\033[0m'
else
    C_B=; C_D=; C_R=; C_G=; C_Y=; C_C=; C_0=
fi

step() { printf '%s==>%s %s%s%s\n' "$C_C" "$C_0" "$C_B" "$*" "$C_0"; }
info() { printf '    %s\n' "$*"; }
ok()   { printf '%s ok%s %s\n' "$C_G" "$C_0" "$*"; }
warn() { printf '%swarn%s %s\n' "$C_Y" "$C_0" "$*" >&2; }
die()  { printf '%s err%s %s\n' "$C_R" "$C_0" "$*" >&2; exit 1; }

usage() {
    cat <<USAGE
LarpGuess setup - build, test and install helper

Usage: ./setup.sh [options] [command]

Commands:
  (none)       build LarpGuess, then offer to install it as a terminal command
  clean        remove generated build-system files (only before configure)
  uninstall    remove a previous install made by this script

Options:
  -y, --yes            answer yes to all questions (install to the default prefix)
  -n, --no-install     build only, do not ask about installing
  -c, --check          run the test-suite ('make check') after building
  -p, --prefix DIR     install prefix (skips the location question)
  -j, --jobs N         parallel make jobs (default: number of CPUs)
  -v, --verbose        show full configure/make output instead of setup.log
  -h, --help           show this help

Environment: NO_COLOR=1 disables colors, CC / CFLAGS are passed to configure.
USAGE
}

# ask "question" default(y|n) -> returns 0 for yes
ask() {
    local q=$1 def=${2:-y} hint ans
    [ "$def" = y ] && hint='[Y/n]' || hint='[y/N]'
    if [ "$ASSUME_YES" = 1 ]; then
        [ "$def" = y ] && return 0 || return 1
    fi
    [ -t 0 ] || { [ "$def" = y ] && return 0 || return 1; }
    while :; do
        read -r -p "$C_B?$C_0 $q $hint " ans || return 1
        case "${ans:-$def}" in
            y|Y|yes|YES) return 0 ;;
            n|N|no|NO)   return 1 ;;
            *) echo "    please answer y or n" ;;
        esac
    done
}

# run_logged "description" cmd...  (output goes to setup.log unless --verbose)
run_logged() {
    local desc=$1; shift
    step "$desc"
    if [ "$VERBOSE" = 1 ]; then
        "$@" || die "'$*' failed"
    else
        printf '\n$ %s\n' "$*" >>"$LOG_FILE"
        if ! "$@" >>"$LOG_FILE" 2>&1; then
            echo "--- last lines of $LOG_FILE ---" >&2
            tail -n 25 "$LOG_FILE" >&2
            die "'$*' failed (full log: $LOG_FILE)"
        fi
    fi
}

is_termux() { [ -n "${TERMUX_VERSION:-}" ] || [ -d /data/data/com.termux/files/usr ]; }

pkg_hint() {
    # $1 = what is missing
    if is_termux;                          then echo "pkg install $1"
    elif command -v apt-get >/dev/null 2>&1; then echo "sudo apt-get install $1"
    elif command -v dnf >/dev/null 2>&1;     then echo "sudo dnf install $1"
    elif command -v pacman >/dev/null 2>&1;  then echo "sudo pacman -S $1"
    elif command -v apk >/dev/null 2>&1;     then echo "apk add $1"
    elif command -v brew >/dev/null 2>&1;    then echo "brew install $1"
    else echo "install: $1"; fi
}

num_cpus() {
    nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null \
        || getconf _NPROCESSORS_ONLN 2>/dev/null || echo 1
}

# ------------------------------ arguments -----------------------------------

ASSUME_YES=0; NO_INSTALL=0; RUN_CHECK=0; VERBOSE=0
PREFIX_ARG=; JOBS=; COMMAND=build

while [ $# -gt 0 ]; do
    case "$1" in
        -y|--yes)        ASSUME_YES=1 ;;
        -n|--no-install) NO_INSTALL=1 ;;
        -c|--check)      RUN_CHECK=1 ;;
        -v|--verbose)    VERBOSE=1 ;;
        -p|--prefix)     [ $# -ge 2 ] || die "$1 needs a directory"; PREFIX_ARG=$2; shift ;;
        --prefix=*)      PREFIX_ARG=${1#*=} ;;
        -j|--jobs)       [ $# -ge 2 ] || die "$1 needs a number"; JOBS=$2; shift ;;
        --jobs=*)        JOBS=${1#*=} ;;
        -h|--help)       usage; exit 0 ;;
        clean)           COMMAND=clean ;;
        uninstall)       COMMAND=uninstall ;;
        build)           COMMAND=build ;;
        *) usage >&2; die "unknown argument: $1" ;;
    esac
    shift
done
JOBS=${JOBS:-$(num_cpus)}
case "$JOBS" in ''|*[!0-9]*) die "--jobs needs a positive number" ;; esac

# ------------------------------- commands -----------------------------------

do_clean() {
    if [ -e Makefile ]; then
        echo "I can not clean. Use 'make distclean' (or 'make distclean && ./setup.sh clean')."
        exit 0
    fi
    echo "Vanishing the generated build files"
    rm -rf aclocal.m4 autom4te.cache compile confdefs.h config.* configure \
           depcomp install-sh Makefile.in missing src/Makefile.in test-driver \
           tests/Makefile.in "$LOG_FILE" "$PREFIX_FILE"
    exit 0
}

# Writable? Otherwise try sudo. Prints the command prefix to use (maybe empty).
priv_cmd() {
    local dir=$1
    while [ ! -d "$dir" ] && [ "$dir" != / ]; do dir=$(dirname "$dir"); done
    if [ -w "$dir" ]; then echo ""; return 0; fi
    if [ "$(id -u)" = 0 ]; then echo ""; return 0; fi
    if command -v sudo >/dev/null 2>&1; then echo "sudo"; return 0; fi
    return 1
}

do_uninstall() {
    [ -e Makefile ] || die "no Makefile found; run ./setup.sh first"
    local prefix=${PREFIX_ARG:-}
    [ -z "$prefix" ] && [ -r "$PREFIX_FILE" ] && prefix=$(cat "$PREFIX_FILE")
    [ -n "$prefix" ] || die "unknown prefix; use: ./setup.sh uninstall --prefix DIR"
    local sudo_cmd
    sudo_cmd=$(priv_cmd "$prefix/bin") || die "$prefix is not writable and sudo is missing"
    step "Removing LarpGuess from $prefix"
    $sudo_cmd make uninstall prefix="$prefix" || die "make uninstall failed"
    rm -f "$PREFIX_FILE"
    ok "uninstalled (PATH lines you added to your shell rc file are left untouched)"
    exit 0
}

case "$COMMAND" in
    clean)     do_clean ;;
    uninstall) do_uninstall ;;
esac

# ------------------------------- build --------------------------------------

: >"$LOG_FILE"
printf '%sLarpGuess setup%s  %s(log: setup.log)%s\n\n' "$C_B" "$C_0" "$C_D" "$C_0"

step "Checking build tools"
missing=
for tool in make; do
    command -v "$tool" >/dev/null 2>&1 || missing="$missing $tool"
done
if [ -z "${CC:-}" ] && ! command -v cc >/dev/null 2>&1 \
   && ! command -v gcc >/dev/null 2>&1 && ! command -v clang >/dev/null 2>&1; then
    missing="$missing a-C-compiler"
fi
need_autoreconf=0
if [ ! -x configure ] || [ configure.ac -nt configure ]; then
    need_autoreconf=1
    for tool in autoreconf automake autoconf; do
        command -v "$tool" >/dev/null 2>&1 || missing="$missing $tool"
    done
fi
if [ -n "$missing" ]; then
    warn "missing:$missing"
    if is_termux; then
        info "try: $(pkg_hint 'clang make autoconf automake libtool')"
    else
        info "try: $(pkg_hint 'build-essential autoconf automake')  (package names vary by distro)"
    fi
    die "install the missing tools and run ./setup.sh again"
fi
ok "tools found"

if [ "$need_autoreconf" = 1 ]; then
    run_logged "Generating configure (autoreconf -i)" autoreconf -i
fi

run_logged "Configuring" ./configure
run_logged "Compiling (make -j$JOBS)" make -j"$JOBS"
[ -x src/larpguess ] || die "build finished but src/larpguess is missing"
ok "built $(src/larpguess --version 2>&1 | grep -m1 -i larpguess || echo larpguess)"

if [ "$RUN_CHECK" = 1 ]; then
    run_logged "Running tests (make check)" make check
    ok "tests passed"
fi

# ------------------------------- install ------------------------------------

[ "$NO_INSTALL" = 1 ] && {
    echo; ok "done. Run it with: $SCRIPT_DIR/src/larpguess --help"; exit 0; }

echo
if command -v larpguess >/dev/null 2>&1; then
    info "A 'larpguess' command already exists: $(command -v larpguess) (it would be replaced or shadowed)"
fi

if ! ask "Install LarpGuess as a real terminal command (larpguess)?" y; then
    ok "skipped. Run it with: $SCRIPT_DIR/src/larpguess --help"
    info "You can install later with: ./setup.sh --check -y   or   make install"
    exit 0
fi

# choose prefix
prefix=$PREFIX_ARG
if [ -z "$prefix" ]; then
    if is_termux && [ -n "${PREFIX:-}" ]; then
        prefix=$PREFIX
        info "Termux detected: installing to $prefix"
    elif [ "$ASSUME_YES" = 1 ] || [ ! -t 0 ]; then
        [ "$(id -u)" = 0 ] && prefix=/usr/local || prefix="$HOME/.local"
    else
        echo "  Where should it go?"
        echo "    1) $HOME/.local   - just for you, no root needed ${C_D}(recommended)${C_0}"
        echo "    2) /usr/local     - for all users (uses sudo if needed)"
        echo "    3) custom directory"
        while :; do
            read -r -p "$C_B?$C_0 choice [1] " choice || choice=1
            case "${choice:-1}" in
                1) prefix="$HOME/.local"; break ;;
                2) prefix=/usr/local; break ;;
                3) read -r -p "  prefix (e.g. /opt/larpguess): " prefix
                   [ -n "$prefix" ] && break ;;
                *) echo "    please enter 1, 2 or 3" ;;
            esac
        done
    fi
fi
case "$prefix" in /*) ;; *) prefix="$PWD/$prefix" ;; esac

sudo_cmd=$(priv_cmd "$prefix/bin") || die "$prefix is not writable and sudo is not available; choose another prefix"
[ -n "$sudo_cmd" ] && info "$prefix needs elevated rights, using sudo"

step "Installing to $prefix"
if [ "$VERBOSE" = 1 ]; then
    $sudo_cmd make install prefix="$prefix" || die "make install failed"
else
    $sudo_cmd make install prefix="$prefix" >>"$LOG_FILE" 2>&1 \
        || { tail -n 25 "$LOG_FILE" >&2; die "make install failed (log: $LOG_FILE)"; }
fi
echo "$prefix" >"$PREFIX_FILE"
bindir="$prefix/bin"
ok "installed: $bindir/larpguess, larpguess-histogram, seek_script"

# PATH handling
case ":$PATH:" in
    *":$bindir:"*) on_path=1 ;;
    *) on_path=0 ;;
esac

if [ "$on_path" = 0 ]; then
    warn "$bindir is not in your PATH yet"
    line="export PATH=\"$bindir:\$PATH\""
    case "$(basename "${SHELL:-bash}")" in
        zsh)  rc="$HOME/.zshrc" ;;
        bash) rc="$HOME/.bashrc" ;;
        *)    rc= ;;
    esac
    if [ -n "$rc" ] && [ "$ASSUME_YES" = 0 ] && ask "Add it to $rc automatically?" y; then
        if grep -qsF "$line" "$rc"; then
            info "already present in $rc"
        else
            printf '\n# added by LarpGuess setup.sh\n%s\n' "$line" >>"$rc"
            ok "added to $rc"
        fi
        info "open a new terminal, or run: source $rc"
    else
        info "add this to your shell startup file:"
        info "  $line"
    fi
    export PATH="$bindir:$PATH"
fi

if "$bindir/larpguess" --version >/dev/null 2>&1; then
    ok "verified: $("$bindir/larpguess" --version 2>&1 | grep -m1 -i larpguess)"
else
    warn "installed, but '$bindir/larpguess --version' did not run cleanly"
fi

echo
printf '%sAll set.%s Try:  larpguess --help   |   larpguess   (interactive menu)\n' "$C_G" "$C_0"
info "Remove later with: ./setup.sh uninstall"

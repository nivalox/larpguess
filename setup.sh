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
  -d, --detail         show all build detail logs (full configure/make output)
                       instead of the default progress bar; -v/--verbose also work
  -h, --help           show this help

By default each stage shows a progress bar and ends with a success or failure
report; the full output is kept in setup.log. If a stage fails, the last lines
of the log are printed.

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

# ----------------------------- progress bar ---------------------------------

CURSOR_HIDDEN=0
cursor_show() { [ "$CURSOR_HIDDEN" = 1 ] && printf '\033[?25h\033[?7h' && CURSOR_HIDDEN=0; return 0; }
cursor_hide() { printf '\033[?25l'; CURSOR_HIDDEN=1; }
CHILD_PID=
on_interrupt() {
    [ -n "$CHILD_PID" ] && kill "$CHILD_PID" 2>/dev/null
    cursor_show
    printf '\r\033[K%s err%s interrupted\n' "$C_R" "$C_0" >&2
    exit 130
}
trap cursor_show EXIT
trap on_interrupt INT TERM

# Interactive progress bars need a real terminal; otherwise print plain lines.
if [ -t 1 ] && [ "${TERM:-dumb}" != dumb ]; then FANCY=1; else FANCY=0; fi

# Rough number of objects `make` will compile, used to scale the compile bar.
count_make_objects() {
    local n=0 f
    for f in src/*.c src/*/*.c src/jpeg-6b-steg/j*.c; do [ -f "$f" ] && n=$((n + 1)); done
    echo $((n > 0 ? n : 60))
}

# bar PERCENT WIDTH -> prints [#####-----]
bar() {
    local pct=$1 w=$2 fill i out=
    fill=$((pct * w / 100))
    for ((i = 0; i < w; i++)); do
        if [ "$i" -lt "$fill" ]; then out="$out#"; else out="$out-"; fi
    done
    printf '%s' "$out"
}

# Terminal width, re-read now and then so rotating the phone/resizing works.
term_cols() {
    local c=
    c=$(stty size 2>/dev/null </dev/tty | cut -d' ' -f2)
    case "$c" in ''|*[!0-9]*) c=${COLUMNS:-}; esac
    case "$c" in ''|*[!0-9]*) c=$(tput cols 2>/dev/null) ;; esac
    case "$c" in ''|*[!0-9]*|0) c=80 ;; esac
    echo "$c"
}

# draw_status SYMBOL COLOR PERCENT|FAILED DESC SECONDS [newline]
# Draws ONE line that is always shorter than the terminal width, so \r can
# really return to its start (a line that wraps makes every redraw a new row).
draw_status() {
    local sym=$1 col=$2 pct=$3 desc=$4 secs=$5 nl=${6:-} cols w room pcttxt
    cols=${TERM_COLS:-80}
    w=30; [ $((cols - 33)) -lt $w ] && w=$((cols - 33))   # keep ~14 columns for the name
    [ "$w" -lt 6 ] && w=6
    room=$((cols - 1 - (w + 19)))
    if [ "$room" -lt 4 ]; then desc=
    elif [ ${#desc} -gt "$room" ]; then desc="${desc:0:room-3}..."; fi
    if [ "$pct" = FAILED ]; then pcttxt=" FAIL"; pct=0; else pcttxt=$(printf '%3d%%' "$pct"); fi
    printf '\r\033[K %s%s%s [%s%s%s] %s %s %s(%ss)%s%s' \
        "$col" "$sym" "$C_0" "$col" "$(bar "$pct" "$w")" "$C_0" \
        "$pcttxt" "$desc" "$C_D" "$secs" "$C_0" "$nl"
}

# stage_percent KIND LOG_OFFSET -> 0..99 estimate of how far a stage is
stage_percent() {
    local kind=$1 off=$2 n pct
    case "$kind" in
        make)
            n=$(tail -c +$((off + 1)) "$LOG_FILE" 2>/dev/null | grep -c -- ' -c ')
            pct=$((n * 100 / OBJ_TOTAL)) ;;
        *)
            # configure / autoreconf / check / install: count output lines and
            # ease towards 100 so the bar always moves but never claims "done".
            n=$(tail -c +$((off + 1)) "$LOG_FILE" 2>/dev/null | wc -l)
            pct=$((n * 100 / (n + ${STAGE_K:-40}))) ;;
    esac
    [ "$pct" -gt 99 ] && pct=99
    echo "$pct"
}

# run_logged "description" [kind] cmd...
#   kind is one of: make, generic (default). Without --detail the output goes
#   to setup.log while a progress bar is drawn; with --detail it is shown (and
#   also appended to setup.log).
STAGE_RESULT_RC=0
run_logged() {
    local desc=$1 kind=generic start off pct spin='|/-\' i=0 rc t0 secs
    shift
    case "${1:-}" in make|generic) kind=$1; shift ;; esac

    printf '\n$ %s\n' "$*" >>"$LOG_FILE"

    if [ "$DETAIL" = 1 ]; then
        step "$desc"
        "$@" 2>&1 | tee -a "$LOG_FILE"
        rc=${PIPESTATUS[0]}
        if [ "$rc" -ne 0 ]; then
            printf '%s FAIL%s %s (exit %s)\n' "$C_R" "$C_0" "$desc" "$rc" >&2
            die "'$*' failed (full log: $LOG_FILE)"
        fi
        ok "$desc"
        return 0
    fi

    off=$(wc -c <"$LOG_FILE")
    t0=$SECONDS
    "$@" >>"$LOG_FILE" 2>&1 &
    CHILD_PID=$!

    if [ "$FANCY" = 1 ]; then
        cursor_hide
        printf '\033[?7l'                      # no auto-wrap while drawing
        TERM_COLS=$(term_cols)
        while kill -0 "$CHILD_PID" 2>/dev/null; do
            pct=$(stage_percent "$kind" "$off")
            draw_status "${spin:i%4:1}" "$C_C" "$pct" "$desc" "$((SECONDS - t0))"
            i=$((i + 1))
            [ $((i % 20)) -eq 0 ] && TERM_COLS=$(term_cols)
            sleep 0.1
        done
    else
        printf '... %s\n' "$desc"
    fi
    wait "$CHILD_PID"; rc=$?
    CHILD_PID=
    secs=$((SECONDS - t0))

    if [ "$rc" -eq 0 ]; then
        if [ "$FANCY" = 1 ]; then
            draw_status "+" "$C_G" 100 "$desc" "$secs" $'\n'
            printf '\033[?7h'
            cursor_show
        else
            printf '    done: %s (%ss)\n' "$desc" "$secs"
        fi
        return 0
    fi

    [ "$FANCY" = 1 ] && { draw_status "x" "$C_R" FAILED "$desc" "$secs" $'\n'
        printf '\033[?7h'; cursor_show; }
    echo "--- last lines of $LOG_FILE ---" >&2
    tail -n 25 "$LOG_FILE" >&2
    die "$desc failed (exit $rc) - full log: $LOG_FILE  (re-run with --detail to watch it live)"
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

ASSUME_YES=0; NO_INSTALL=0; RUN_CHECK=0; DETAIL=0
PREFIX_ARG=; JOBS=; COMMAND=build

while [ $# -gt 0 ]; do
    case "$1" in
        -y|--yes)        ASSUME_YES=1 ;;
        -n|--no-install) NO_INSTALL=1 ;;
        -c|--check)      RUN_CHECK=1 ;;
        -d|--detail|-v|--verbose) DETAIL=1 ;;
        -p|--prefix)     [ $# -ge 2 ] || die "$1 needs a directory"; PREFIX_ARG=$2; shift ;;
        --prefix=*)      PREFIX_ARG=${1#*=} ;;
        -j|--jobs)       [ $# -ge 2 ] || die "$1 needs a number"; JOBS=$2; shift ;;
        --jobs=*)        JOBS=${1#*=} ;;
        -j[0-9]*)        JOBS=${1#-j} ;;
        -h|--help)       usage; exit 0 ;;
        '#'*)            break ;;   # a pasted shell comment (zsh doesn't ignore '#' interactively)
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
           tests/Makefile.in extras/man/larpguess.1 extras/man/seek_script.1 "$LOG_FILE" "$PREFIX_FILE"
    exit 0
}

# Writable? Otherwise try sudo. Prints the command prefix to use (maybe empty).
# Every directory given is checked: /usr/local/bin can be writable while
# /usr/local/share/man is not (GitHub runners), and a half install is worse
# than asking for sudo.
priv_cmd() {
    local dir need=0
    for dir in "$@"; do
        while [ ! -d "$dir" ] && [ "$dir" != / ]; do dir=$(dirname "$dir"); done
        [ -w "$dir" ] || need=1
    done
    if [ "$need" = 0 ]; then echo ""; return 0; fi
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
    sudo_cmd=$(priv_cmd "$prefix/bin" "$prefix/share/man/man1") || die "$prefix is not writable and sudo is missing"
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
if [ "$DETAIL" = 1 ]; then
    printf '%sLarpGuess setup%s  %s(detail mode; log also saved to setup.log)%s\n\n' "$C_B" "$C_0" "$C_D" "$C_0"
else
    printf '%sLarpGuess setup%s  %s(log: setup.log, use -d to see full detail)%s\n\n' "$C_B" "$C_0" "$C_D" "$C_0"
fi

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
if [ ! -x configure ] || [ configure.ac -nt configure ] || [ version.txt -nt configure ] \
   || [ Makefile.am -nt configure ] || [ src/Makefile.am -nt configure ]; then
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
    STAGE_K=30 run_logged "Generating configure (autoreconf -i)" autoreconf -i
fi

STAGE_K=60 run_logged "Configuring" ./configure
OBJ_TOTAL=$(count_make_objects)
run_logged "Compiling (make -j$JOBS)" make make -j"$JOBS"
[ -x src/larpguess ] || die "build finished but src/larpguess is missing"
ok "build successful: $(src/larpguess --version 2>&1 | grep -m1 -i larpguess | sed 's/ - .*//' || echo larpguess)"

if [ "$RUN_CHECK" = 1 ]; then
    STAGE_K=25 run_logged "Running tests (make check)" generic make check
    ok "tests successful"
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

sudo_cmd=$(priv_cmd "$prefix/bin" "$prefix/share/man/man1") || die "$prefix is not writable and sudo is not available; choose another prefix"
[ -n "$sudo_cmd" ] && info "$prefix needs elevated rights, using sudo"

# let sudo ask for the password before the progress bar takes over the line
[ -n "$sudo_cmd" ] && { sudo -v || die "could not get elevated rights"; }
run_logged "Installing to $prefix" generic $sudo_cmd make install prefix="$prefix"
echo "$prefix" >"$PREFIX_FILE"
bindir="$prefix/bin"
ok "install successful: $bindir/larpguess (short: larp), larpguess-histogram, seek_script"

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
    ok "verified: $("$bindir/larpguess" --version 2>&1 | grep -m1 -i larpguess | sed 's/ - .*//')"
else
    warn "installed, but '$bindir/larpguess --version' did not run cleanly"
fi

echo
printf '%sAll set.%s Try:  larpguess --help   |   larpguess   (interactive menu)\n' "$C_G" "$C_0"
info "Remove later with: ./setup.sh uninstall"

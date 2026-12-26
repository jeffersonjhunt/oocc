#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# ci/ilp32.sh: does a cc65 built where long is 32 bits compile as this host's does? (oocc#123, design revision 3's
# T1.) The compiler holds every compile-time integer in IValT, 64 bits on every host (src/cc65/ival.h), so that
# CC65.816, whose host long is OODOS's 32 bits, folds and prints as the Linux and macOS builds do, where long is 64.
# A value left in a long anywhere on its way (a holder, a parameter, a local, a shift, a literal, a print) changes
# what a 32-bit-long build makes, and nothing on a 64-bit host shows it. This builds cc65 with gcc for linux/386
# (ci/ilp32.Dockerfile: Alpine, musl; long 32 bits, int 32 as on the host, so it is no substitute for
# test/oodos/cc.sh, whose CC65.816 has OODOS's 16-bit int) with -Werror=format (src/Makefile) and the shift and
# signed-overflow sanitizers trapping, and compiles with it, in the container, every C file of test/corpus/ref, val
# and misc, test/oocc/c and err, and test/oodos, each in cc.sh's three ways (-t oodos -O, -t oodos, -O) and a
# fourth, --standard c99 -O, for the scanner's C99-only paths (an unsuffixed decimal over 2^31 - 1 is long long
# there: code review CR-3); each with -I include. BINDIR's cc65 compiles the same here, the same ways. The assembly, the messages and the exit code of
# every compile must be the same, byte for byte; a sanitizer's trap is an exit code no host compile gives.
#
# Nothing is installed or mounted: the tree goes into the image build as a tar on stdin (src, include, test and this
# script), and the results come out by docker cp from a container made of the image and never started. The image is
# tagged oocc-ilp32 and rebuilt from its cached layers each run; Alpine's image and build-base are fetched the first
# time on a host. On x86-64, linux/386 runs natively; elsewhere Docker emulates it, slowly.
#
# Usage: ci/ilp32.sh BINDIR          (from the tree's top; BINDIR has this tree's host cc65)
#        ci/ilp32.sh --compile CC65 OUT   (internal: the compiles, with CC65, into OUT)
set -e
export SOURCE_DATE_EPOCH="${SOURCE_DATE_EPOCH:-1796385600}"

# --compile CC65 OUT: each file in each way, into OUT/WAY/FILE.s, .msg (stdout and stderr) and .rc (exit code)
if [ "${1:-}" = --compile ]; then
    CC=$(cd "$(dirname "$2")" && pwd)/$(basename "$2")
    OUT=$3
    { find test/corpus/ref test/corpus/val test/corpus/misc -name '*.c' -type f
      ls test/oocc/c/*.c test/oocc/err/*.c test/oodos/*.c; } | LC_ALL=C sort >"$OUT.files"
    for w in 1 2 3 4; do
        while read -r f; do
            mkdir -p "$OUT/$w/$(dirname "$f")"
        done <"$OUT.files"
    done
    # one compile a line, WAY FILE (no path has a space): two words a compile
    for w in 1 2 3 4; do sed "s/^/$w /" "$OUT.files"; done |
        xargs -P "$(nproc 2>/dev/null || echo 4)" -n 2 sh -c '
            case $3 in 1) o="-t oodos -O" ;; 2) o="-t oodos" ;; 3) o="-O" ;; 4) o="--standard c99 -O" ;; esac
            set +e
            # shellcheck disable=SC2086 # o is words
            "$1" $o -I include -o "$2/$3/$4.s" "$4" >"$2/$3/$4.msg" 2>&1
            echo $? >"$2/$3/$4.rc"
            exit 0' _ "$CC" "$OUT"
    rm -f "$OUT.files"
    exit 0
fi

[ $# -eq 1 ] || { echo "usage: $0 BINDIR" >&2; exit 2; }
BIN=$(cd "$1" && pwd)
R=$(cd "$(dirname "$0")/.." && pwd)
cd "$R"
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-ilp32.XXXXXX")
C=
trap '[ -z "$C" ] || docker rm "$C" >/dev/null 2>&1; rm -rf "$W"' EXIT

# The 32-bit-long build and its compiles, in the image, with the host cc65's BUILD_ID ("cc65 (oocc) 1.14.0 - Git
# abc1234": what follows " - ", or none)
id=$("$BIN/cc65" -V 2>&1 | sed -n 's/^cc65 (oocc) [0-9.]* - //p' | head -1)
tar -c src include test ci/ilp32.sh ci/ilp32.Dockerfile |
    docker build --platform linux/386 -q -t oocc-ilp32 --build-arg "BUILD_ID=${id:-N/A}" \
        -f ci/ilp32.Dockerfile - >"$W/build.log" 2>&1 ||
    { cat "$W/build.log"; echo "ilp32: the linux/386 build failed"; exit 1; }
C=$(docker create --platform linux/386 oocc-ilp32 true)
docker cp "$C:/out" "$W/ilp32" >/dev/null

# The same compiles here
sh ci/ilp32.sh --compile "$BIN/cc65" "$W/host"

# Compared: every file on either side; each compile left its messages and exit code at least
n=$( (cd "$W/host" && find . -type f) | wc -l | tr -d ' ')
c=$( (cd "$W/host" && find . -name '*.rc' -type f) | wc -l | tr -d ' ')
[ "$c" -gt 0 ] || { echo "ilp32: no compile ran"; exit 1; }
if diff -r "$W/host" "$W/ilp32" >"$W/diff" 2>&1; then
    echo "ilp32: SAME: $c compiles, $n files, the host's cc65 and the 32-bit-long one's (assembly, messages, exit codes)"
    exit 0
fi
grep '^diff -r\|^Only in' "$W/diff" | sed 's#'"$W"'/##g' | head -100
echo "ilp32: the first differences:"
sed -n '1,60p' "$W/diff" | sed 's#'"$W"'/##g'
echo "ilp32: DIFFERENT: $(grep -c '^diff -r\|^Only in' "$W/diff") of $n files"
exit 1

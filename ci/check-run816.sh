#!/bin/sh
# run816's self-test (oocc C0, U4): the hand-written 65816 program in util/run816/test must print its line and
# exit 42; the same program built with -D WRONG (exit 43) must be rejected, so this check is seen to fail.
#
# Usage: ci/check-run816.sh RUN816 BINDIR    (BINDIR holds this tree's ca65 and ld65)

set -e
[ $# -eq 2 ] || { echo "usage: $0 RUN816 BINDIR" >&2; exit 2; }
RUN816=$1
BIN=$2
T=$(cd "$(dirname "$0")/../util/run816/test" && pwd)
W=$(mktemp -d "${TMPDIR:-/tmp}/check-run816.XXXXXX")
EXPECT="run816 self-test: native, JSL to bank 2, stack-relative"

build() { # build NAME [ca65 options]
    n=$1; shift
    "$BIN/ca65" --cpu 65816 "$@" -o "$W/$n.o" "$T/selftest.s"
    "$BIN/ld65" -C "$T/selftest.cfg" -o "$W/$n.bin" "$W/$n.o"
}

# check NAME: 0 if the image printed EXPECT and exited 42.
check() {
    set +e
    out=$("$RUN816" -c "$W/$1.bin" 2>"$W/$1.err")
    rc=$?
    set -e
    echo "$1: exit $rc, printed \"$out\", $(cat "$W/$1.err")"
    [ "$rc" -eq 42 ] && [ "$out" = "$EXPECT" ]
}

"$RUN816" --version
build good
build wrong -D WRONG
if ! check good; then
    echo "FAIL: run816's self-test"; rm -rf "$W"; exit 1
fi
if check wrong; then
    echo "FAIL: the -D WRONG build (exit 43) passed: the check can't fail"; rm -rf "$W"; exit 1
fi
echo "run816 self-test passed; the -D WRONG build was rejected"
rm -rf "$W"

#!/bin/sh
# oocc C4(b): the large data model (spec/abi-65816.md section 9, plans/c4-large-data.md) under run816. Every
# library-free test in test/oocc/c (those with no #include: the large model's library is C4(c)'s) and every test in
# test/oocc/large/ is compiled with cc65 --native816 --data-model large, linked with test/oocc/large/crt0.s (static
# data in bank 2, DBR set to it) and the runtime helpers (libsrc/native816/rt816.s) by large.cfg, and run; its exit
# code must be the one its "expect: N" comment gives. run816 turns a crash into 255 and a hang into 254.
# Then the checks are shown to fail: ret42.c held to 43 must be reported as a failure; and the model guard (9.1): a
# large object must not link with the small model's library, nor a small one with the large crt0.
#
# Usage: test/oocc/large/run.sh RUN816 BINDIR
# OOCC_OPT: options given to every compile here, "-O" for the optimizer's run; empty, the compiler's own code.
set -e
[ $# -eq 2 ] || { echo "usage: $0 RUN816 BINDIR" >&2; exit 2; }
RUN816=$1
BIN=$2
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../../.." && pwd)
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-large.XXXXXX")
CC="--native816 --data-model large"

"$BIN/ca65" -o "$W/crt0.o" "$H/crt0.s"
"$BIN/ca65" -o "$W/rt816.o" "$R/libsrc/native816/rt816.s"

# one FILE EXPECT: 0 if FILE built in the large model and exited EXPECT
one() {
    n=$(basename "$1" .c)
    # shellcheck disable=SC2086 # options are words
    "$BIN/cc65" $CC $OOCC_OPT -W -unused-param -o "$W/$n.s" "$1" &&
    "$BIN/ca65" -o "$W/$n.o" "$W/$n.s" &&
    "$BIN/ld65" -C "$H/large.cfg" -o "$W/$n.bin" "$W/crt0.o" "$W/$n.o" "$W/rt816.o" || return 1
    set +e
    "$RUN816" -x 10000000 "$W/$n.bin" <"/dev/null" >"$W/$n.out" 2>&1
    rc=$?
    set -e
    [ "$rc" -eq "$2" ] || { echo "$n: exit $rc, expected $2 $(cat "$W/$n.out")"; return 1; }
}

pass=0
fail=0
for t in "$R"/test/oocc/c/*.c "$H"/*.c; do
    [ -f "$t" ] || continue
    grep -q '#include' "$t" && continue
    expect=$(sed -n 's/.*expect: \([0-9][0-9]*\).*/\1/p' "$t" | head -1)
    if [ -z "$expect" ]; then
        echo "$(basename "$t"): no 'expect: N' comment"
        fail=$((fail + 1))
    elif one "$t" "$expect"; then
        pass=$((pass + 1))
    else
        fail=$((fail + 1))
    fi
done
if [ "$pass" -lt 30 ]; then
    echo "FAIL: only $pass tests passed: fewer found than there are"
    fail=$((fail + 1))
fi
# Review F2: under -O, volatile reads through pointers whose values are unused stay (volread.c: five loads)
# shellcheck disable=SC2086 # options are words
"$BIN/cc65" $CC -O -o "$W/volread-O.s" "$H/volread.c"
nread=$(grep -c 'lda[[:space:]]*\[r0\],y' "$W/volread-O.s" || true)
if [ "$nread" -ne 5 ]; then
    echo "FAIL: volread.c with -O reads through a pointer $nread times, not 5: a volatile read was dropped"
    fail=$((fail + 1))
fi
if one "$R/test/oocc/c/ret42.c" 43 >/dev/null; then
    echo "FAIL: ret42.c held to 43 passed: the check can't fail"
    fail=$((fail + 1))
fi
# The model guard: a large object with the small library (crt0 included), and a small object with the large crt0
if [ -f "$R/lib/native816.lib" ] &&
    "$BIN/ld65" -C "$R/lib/native816.cfg" -o "$W/mix1.bin" "$W/ret42.o" "$R/lib/native816.lib" >/dev/null 2>&1; then
    echo "FAIL: a large-model object linked with the small model's library"
    fail=$((fail + 1))
fi
# shellcheck disable=SC2086 # options are words
"$BIN/cc65" --native816 $OOCC_OPT -o "$W/small.s" "$R/test/oocc/c/ret42.c"
"$BIN/ca65" -o "$W/small.o" "$W/small.s"
if "$BIN/ld65" -C "$H/large.cfg" -o "$W/mix2.bin" "$W/crt0.o" "$W/small.o" "$W/rt816.o" >/dev/null 2>&1; then
    echo "FAIL: a small-model object linked with the large model's crt0"
    fail=$((fail + 1))
fi
rm -rf "$W"
echo "large data model tests: $pass passed, $fail failed"
[ "$fail" -eq 0 ]

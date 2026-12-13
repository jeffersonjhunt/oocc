#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc C4(b): the large data model (spec/abi-65816.md section 9, plans/c4-large-data.md) under run816. Every
# library-free test in test/oocc/c (those with no #include: the large model's library is C4(c)'s) and every test in
# test/oocc/large/ is compiled with cc65 --model large, linked with test/oocc/large/crt0.s (static
# data in bank 2, DBR set to it) and the runtime helpers (libsrc/rt816.s) by large.cfg, and run; its exit
# code must be the one its "expect: N" comment gives. run816 turns a crash into 255 and a hang into 254. All 44 must
# run (a test in test/oocc/large/ with #include is a failure, not skipped); volread.c's volatile reads must survive -O.
# Then the checks are shown to fail: ret42.c held to 43 must be reported as a failure; and the models' markers (9.1):
# a LARGE object must not link with MEDIUM's library (lib/oocc-medium.lib, which must be built, as lib/oocc-large.lib
# must), nor with its memcpy alone, nor a MEDIUM one with the LARGE crt0 or LARGE's library; a 1.0 small-model
# object (importing __oocc_model_small, MEDIUM's alias) must link with MEDIUM's library and run, and must not link
# with LARGE's library or crt0.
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
CC="--model large"

"$BIN/ca65" -o "$W/crt0.o" "$H/crt0.s"
"$BIN/ca65" -o "$W/rt816.o" "$R/libsrc/rt816.s"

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
    if grep -q '#include' "$t"; then
        case $t in
        "$H"/*) echo "$(basename "$t"): a large-model test with #include can't run here"; fail=$((fail + 1)) ;;
        esac
        continue
    fi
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
# Every test that runs today: 36 library-free ones from test/oocc/c and test/oocc/large's own 8. Raise it with each new one.
if [ "$pass" -lt 44 ]; then
    echo "FAIL: only $pass tests passed, not 44: fewer found than there are"
    fail=$((fail + 1))
fi
# Review F2: under -O, volatile reads through pointers whose values are unused stay (volread.c: five loads, by
# [r0],y or, at offset 0, [r0]: C4(e))
# shellcheck disable=SC2086 # options are words
"$BIN/cc65" $CC -O -o "$W/volread-O.s" "$H/volread.c"
nread=$(grep -c 'lda[[:space:]]*\[r0\]' "$W/volread-O.s" || true)
if [ "$nread" -ne 5 ]; then
    echo "FAIL: volread.c with -O reads through a pointer $nread times, not 5: a volatile read was dropped"
    fail=$((fail + 1))
fi
if one "$R/test/oocc/c/ret42.c" 43 >/dev/null; then
    echo "FAIL: ret42.c held to 43 passed: the check can't fail"
    fail=$((fail + 1))
fi
# The models' markers (spec/abi-65816.md 9.1): a LARGE object with MEDIUM's library (crt0 included), and a MEDIUM
# object with LARGE's crt0 and with its library, each refused by the marker it imports
L=$R/lib
if [ ! -f "$L/oocc-medium.lib" ] || [ ! -f "$L/oocc-large.lib" ]; then
    echo "FAIL: no lib/oocc-medium.lib or lib/oocc-large.lib (make lib): the markers' checks can't run"
    fail=$((fail + 1))
elif "$BIN/ld65" -C "$L/run816.cfg" -o "$W/mix1.bin" "$W/ret42.o" "$L/oocc-medium.lib" >"$W/mix1.log" 2>&1 ||
    ! grep -q __oocc_model_large "$W/mix1.log"; then
    echo "FAIL: a LARGE object linked with MEDIUM's library, or failed for another reason: $(cat "$W/mix1.log")"
    fail=$((fail + 1))
else
    # Review F3: a LARGE object with the LARGE crt0 that pulls only memcpy from MEDIUM's library: memcpy's bank-0
    # pointers are MEDIUM's, so its import of the marker must fail the link. Without that import (memcpy.s less its
    # .forceimport) the same link goes through: the marker is what fails it. (It fails as the marker pulls MEDIUM's
    # crt0, which exports it, from the library, and that crt0's symbols are the LARGE crt0's too: ld65 reports the
    # first it finds, not the marker.)
    printf 'void *memcpy(void *d, const void *s, unsigned n);\nstatic char src[4] = "abc";\n%s\n' \
        'int main(void) { char d[4]; memcpy(d, src, 4); return d[1]; }' >"$W/mix3.c"
    # shellcheck disable=SC2086 # options are words
    "$BIN/cc65" $CC $OOCC_OPT -o "$W/mix3.s" "$W/mix3.c"
    "$BIN/ca65" -o "$W/mix3.o" "$W/mix3.s"
    grep -v 'forceimport' "$R/libsrc/string/memcpy.s" >"$W/memcpy-free.s"
    "$BIN/ca65" -o "$W/memcpy-free.o" "$W/memcpy-free.s"
    if ! "$BIN/ld65" -C "$H/large.cfg" -o "$W/mix3a.bin" "$W/crt0.o" "$W/mix3.o" "$W/rt816.o" "$W/memcpy-free.o" \
        >/dev/null 2>&1; then
        echo "FAIL: a LARGE object and memcpy without the marker didn't link: the memcpy check proves nothing"
        fail=$((fail + 1))
    elif "$BIN/ld65" -C "$H/large.cfg" -o "$W/mix3b.bin" "$W/crt0.o" "$W/mix3.o" "$W/rt816.o" \
        "$L/oocc-medium.lib" >/dev/null 2>&1; then
        echo "FAIL: a LARGE object linked with MEDIUM's memcpy"
        fail=$((fail + 1))
    fi
    # A MEDIUM object (the default: no option) with LARGE's crt0, and with LARGE's library
    # shellcheck disable=SC2086 # options are words
    "$BIN/cc65" $OOCC_OPT -o "$W/medium.s" "$R/test/oocc/c/ret42.c"
    "$BIN/ca65" -o "$W/medium.o" "$W/medium.s"
    if "$BIN/ld65" -C "$H/large.cfg" -o "$W/mix2.bin" "$W/crt0.o" "$W/medium.o" "$W/rt816.o" >"$W/mix2.log" 2>&1 ||
        ! grep -q __oocc_model_medium "$W/mix2.log"; then
        echo "FAIL: a MEDIUM object linked with LARGE's crt0, or failed for another reason: $(cat "$W/mix2.log")"
        fail=$((fail + 1))
    fi
    if "$BIN/ld65" -C "$L/run816-large.cfg" -o "$W/mix4.bin" "$W/medium.o" "$L/oocc-large.lib" >"$W/mix4.log" 2>&1 ||
        ! grep -q __oocc_model_medium "$W/mix4.log"; then
        echo "FAIL: a MEDIUM object linked with LARGE's library, or failed for another reason: $(cat "$W/mix4.log")"
        fail=$((fail + 1))
    fi
    # 1.0's small-model objects import __oocc_model_small (decision 9): one, made as 1.0's compiler made it, links
    # with MEDIUM's library, which exports the alias, and runs; and is refused by LARGE's library and crt0
    sed 's/__oocc_model_medium/__oocc_model_small/' "$W/medium.s" >"$W/old.s"
    "$BIN/ca65" -o "$W/old.o" "$W/old.s"
    set +e
    "$BIN/ld65" -C "$L/run816.cfg" -o "$W/old.bin" "$W/old.o" "$L/oocc-medium.lib" >"$W/old.log" 2>&1 &&
        "$RUN816" -x 10000000 "$W/old.bin" </dev/null >>"$W/old.log" 2>&1
    rc=$?
    set -e
    if ! grep -q '__oocc_model_small' "$W/old.s" || grep -q '__oocc_model_medium' "$W/old.s"; then
        echo "FAIL: the 1.0-style object doesn't import __oocc_model_small alone: the alias's checks prove nothing"
        fail=$((fail + 1))
    elif [ "$rc" -ne 42 ]; then
        echo "FAIL: a 1.0 small-model object with MEDIUM's library: exit $rc, expected 42: $(cat "$W/old.log")"
        fail=$((fail + 1))
    fi
    if "$BIN/ld65" -C "$L/run816-large.cfg" -o "$W/mix5.bin" "$W/old.o" "$L/oocc-large.lib" >"$W/mix5.log" 2>&1 ||
        ! grep -q __oocc_model_small "$W/mix5.log"; then
        echo "FAIL: a 1.0 small-model object linked with LARGE's library, or failed for another reason:" \
            "$(cat "$W/mix5.log")"
        fail=$((fail + 1))
    fi
    if "$BIN/ld65" -C "$H/large.cfg" -o "$W/mix6.bin" "$W/crt0.o" "$W/old.o" "$W/rt816.o" >"$W/mix6.log" 2>&1 ||
        ! grep -q __oocc_model_small "$W/mix6.log"; then
        echo "FAIL: a 1.0 small-model object linked with LARGE's crt0, or failed for another reason:" \
            "$(cat "$W/mix6.log")"
        fail=$((fail + 1))
    fi
fi
rm -rf "$W"
echo "large data model tests: $pass passed, $fail failed"
[ "$fail" -eq 0 ]

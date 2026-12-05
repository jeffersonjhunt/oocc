#!/bin/sh
# oocc C1(b): the test/val programs that the native 65816 back end compiles so far, each compiled with cc65
# --native816, linked with test/oocc/run816's crt0 and runtime, and run in run816; each must exit 0, as it does on
# the 6502. The list is plans/c1b-expressions.md's, with bug1431 from C1(c) and cc65150311 from C1(d): the library-free programs needing nothing of a later unit
# (the plan names the ones left out and why). A program missing from test/val fails the run, and so does an
# empty list; the last check shows a nonzero exit is caught.
#
# Usage: test/oocc/val.sh RUN816 BINDIR
set -e
[ $# -eq 2 ] || { echo "usage: $0 RUN816 BINDIR" >&2; exit 2; }
RUN816=$1
BIN=$2
H=$(cd "$(dirname "$0")" && pwd)
VAL=$H/../val
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-val.XXXXXX")
L=$H/../../lib
INC="-I $H/../../include/native816"
[ -f "$L/native816.lib" ] && [ -f "$L/native816.cfg" ] ||
    { echo "no lib/native816.lib: build it with make -C libsrc native816" >&2; exit 2; }

LIST="binlit bss-name-decl bug1143warn cc65150311 bug1221 bug1263 bug1320 bug1357-pp bug1431 bug1437 bug1438 bug1853-inline-asm
bug2020-ok bug2231 bug2357 bug2520 bug2523 decl-extern-shadow decl-static-extern decl-static-fwd
float-const-convert postincdec ppshift pr1423 pr1425 pr1833 pragmas struct-by-value void-size1"

# run FILE: run816's exit code for FILE built natively, or 1 with the reason if it didn't build
run() {
    n=$(basename "$1" .c)
    "$BIN/cc65" --native816 $INC -o "$W/$n.s" "$1" >"$W/$n.log" 2>&1 &&
    "$BIN/ca65" -o "$W/$n.o" "$W/$n.s" >>"$W/$n.log" 2>&1 &&
    "$BIN/ld65" -C "$L/native816.cfg" -o "$W/$n.bin" "$W/$n.o" "$L/native816.lib" >>"$W/$n.log" 2>&1 ||
        { echo "$n: didn't build: $(grep -i -m1 'error' "$W/$n.log")"; return 1; }
    set +e
    "$RUN816" -x 50000000 "$W/$n.bin" >/dev/null 2>&1
    rc=$?
    set -e
    return $rc
}

pass=0
fail=0
for n in $LIST; do
    if [ ! -f "$VAL/$n.c" ]; then
        echo "$n: not in test/val"
        fail=$((fail + 1))
    elif run "$VAL/$n.c"; then
        pass=$((pass + 1))
    else
        echo "$n: exit $?, expected 0"
        fail=$((fail + 1))
    fi
done
if [ $((pass + fail)) -eq 0 ]; then
    echo "FAIL: no test/val programs listed"
    fail=1
fi
printf 'int main(void) { return 3; }\n' > "$W/three.c"
if run "$W/three.c"; then
    echo "FAIL: a program exiting 3 passed: the check can't fail"
    fail=$((fail + 1))
fi
rm -rf "$W"
echo "native 65816 test/val programs: $pass passed, $fail failed"
[ "$fail" -eq 0 ]

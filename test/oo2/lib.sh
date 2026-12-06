#!/bin/sh
# oocc C2: lib/oo2.lib on the emulated OO-2 (plans/c2-oo2.md): each test/oo2/c/*.c is built with cc65 --native816,
# linked with lib/oo2.lib by lib/oo2.cfg, run by the ROM monitor on kit oo2/0.9 (oo2run), and what it prints on
# COM1 must be test/oo2/c/NAME.out, line ends as LF. An empty
# set fails; a program that doesn't return to the monitor fails.
#
# Usage: test/oo2/lib.sh BINDIR
# OOCC_OPT: options given to every native compile here, "-O" for the optimizer's run (C3(c), plans/c3-optimiser.md
# answer 2); empty, the compiler's own code.
set -e
# OOCC_MODEL: the data model (C4(c), spec/abi-65816.md section 9): small, the default, or large, which compiles
# with --data-model large and links lib/oo2-large.lib by oo2-large.cfg
case ${OOCC_MODEL:-small} in
    small) MODEL= ; LIBNAME=oo2 ;;
    large) MODEL="--data-model large" ; LIBNAME=oo2-large ;;
    *) echo "$0: OOCC_MODEL is small or large, not '$OOCC_MODEL'" >&2; exit 2 ;;
esac
[ $# -eq 1 ] || { echo "usage: $0 BINDIR" >&2; exit 2; }
BIN=$(cd "$1" && pwd)
R=$(cd "$(dirname "$0")/../.." && pwd)
[ -f "$R/lib/$LIBNAME.lib" ] && [ -f "$R/lib/$LIBNAME.cfg" ] ||
    { echo "no lib/$LIBNAME.lib: build it with make -C libsrc native816" >&2; exit 2; }
PIN=$(head -1 "$R/util/run816/ooe-6502.pin")
OOE=${OOCC_CACHE:-$HOME/.cache/oocc}/ooe-6502-$PIN
[ -f "$OOE/.oocc-built" ] || sh "$R/ci/run816.sh" "$(mktemp -d)" >/dev/null
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-oo2.XXXXXX")
cmake -S "$R/test/oo2" -B "$W/build" -DCMAKE_BUILD_TYPE=Release -Dooe-6502_DIR="$OOE/build" >"$W/build.log" 2>&1 &&
    cmake --build "$W/build" --target oo2run >>"$W/build.log" 2>&1 || { cat "$W/build.log"; echo "FAIL: oo2run"; exit 1; }

pass=0
fail=0
for t in "$R"/test/oo2/c/*.c; do
    n=$(basename "$t" .c)
    if [ ! -f "${t%.c}.out" ]; then echo "$n: no $n.out"; fail=$((fail + 1)); continue; fi
    "$BIN/cc65" --native816 $MODEL $OOCC_OPT -I "$R/include/native816" -o "$W/$n.s" "$t" >"$W/$n.log" 2>&1 &&
    "$BIN/ca65" -o "$W/$n.o" "$W/$n.s" >>"$W/$n.log" 2>&1 &&
    "$BIN/ld65" -C "$R/lib/$LIBNAME.cfg" -o "$W/$n.bin" "$W/$n.o" "$R/lib/$LIBNAME.lib" >>"$W/$n.log" 2>&1 ||
        { echo "$n: didn't build: $(grep -i -m1 error "$W/$n.log")"; fail=$((fail + 1)); continue; }
    # NAME.keys, if there is one: the keys typed for it ("\r" as Return)
    keys=
    [ -f "${t%.c}.keys" ] && keys=$(cat "${t%.c}.keys")
    if ! "$W/build/oo2run" "$OOE/oo2/0.9" "$W/$n.bin" 10 ${keys:+"$keys"} >"$W/$n.com1" 2>"$W/$n.err"; then
        echo "$n: didn't return to the monitor: $(cat "$W/$n.err")"
        fail=$((fail + 1))
    elif cmp -s "$W/$n.com1" "${t%.c}.out"; then
        pass=$((pass + 1))
    else
        echo "$n: COM1 differs from $n.out:"
        diff "${t%.c}.out" "$W/$n.com1" | head -6
        fail=$((fail + 1))
    fi
done
[ "$pass" -gt 0 ] || { echo "no test/oo2/c program passed"; fail=$((fail + 1)); }
rm -rf "$W"
echo "OO-2 library tests: $pass passed, $fail failed"
[ "$fail" -eq 0 ]

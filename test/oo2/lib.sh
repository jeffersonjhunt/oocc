#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc C2: lib/oo2-medium.lib on the emulated OO-2 (plans/c2-oo2.md): each test/oo2/c/*.c is built with cc65,
# linked with lib/oo2-medium.lib by lib/oo2.cfg, run by the ROM monitor on kit oo2/0.9 (oo2run), and what it prints on
# COM1 must be test/oo2/c/NAME.out, line ends as LF. An empty
# set fails; a program that doesn't return to the monitor fails. C4(c): NAME.s beside NAME.c, if there is one, is
# assembled in the same model (__OOCC_LARGE__ defined for the large one) and linked with it. In the large model,
# nested.c is then linked with a memcpy whose MVN stub is in the data bank (test/oocc/measure/farmove_a.s), and it
# must fail: a copy in an interrupt handler rewrites that stub under the copy it interrupted.
# The lean start's exit and flush cases (plans/lean-start.md), test/oocc/lean/*.c, are run the same way, each against
# its NAME.out there, but unclosed.c: the OO-2's library has no files. (Their exit status goes back to the monitor,
# which doesn't show it: test/oocc/run.sh checks it under run816.)
#
# Usage: test/oo2/lib.sh BINDIR
# OOCC_OPT: options given to every native compile here, "-O" for the optimizer's run (C3(c), plans/c3-optimiser.md
# answer 2); empty, the compiler's own code.
set -e
# OOCC_MODEL: the model (C4(c), spec/abi-65816.md section 9): medium, the default (compiled with no option), or
# large, which compiles with --model large and links lib/oo2-large.lib by oo2-large.cfg
case ${OOCC_MODEL:-medium} in
    medium) MODEL= ; LIBNAME=oo2-medium ; CFGNAME=oo2 ;;
    large) MODEL="--model large" ; LIBNAME=oo2-large ; CFGNAME=oo2-large ;;
    *) echo "$0: OOCC_MODEL is medium or large, not '$OOCC_MODEL'" >&2; exit 2 ;;
esac
[ $# -eq 1 ] || { echo "usage: $0 BINDIR" >&2; exit 2; }
BIN=$(cd "$1" && pwd)
R=$(cd "$(dirname "$0")/../.." && pwd)
[ -f "$R/lib/$LIBNAME.lib" ] && [ -f "$R/lib/$CFGNAME.cfg" ] ||
    { echo "no lib/$LIBNAME.lib or lib/$CFGNAME.cfg: build it with make lib" >&2; exit 2; }
PIN=$(head -1 "$R/util/run816/ooe-6502.pin")
OOE=${OOCC_CACHE:-$HOME/.cache/oocc}/ooe-6502-$PIN
[ -f "$OOE/.oocc-built" ] || sh "$R/ci/run816.sh" "$(mktemp -d)" >/dev/null
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-oo2.XXXXXX")
cmake -S "$R/test/oo2" -B "$W/build" -DCMAKE_BUILD_TYPE=Release -Dooe-6502_DIR="$OOE/build" >"$W/build.log" 2>&1 &&
    cmake --build "$W/build" --target oo2run >>"$W/build.log" 2>&1 || { cat "$W/build.log"; echo "FAIL: oo2run"; exit 1; }

# build NAME.c IMAGE [OBJECT...]: NAME.c, and NAME.s if there is one, built in the model and linked into IMAGE, the
# OBJECTs before the library
build() {
    c=$1
    b=$(basename "$1" .c)
    i=$2
    shift 2
    # shellcheck disable=SC2086 # options are words
    "$BIN/cc65" $MODEL $OOCC_OPT -I "$R/include" -o "$W/$b.s" "$c" \
        >"$W/$b.log" 2>&1 &&
    "$BIN/ca65" -o "$W/$b.o" "$W/$b.s" >>"$W/$b.log" 2>&1 || return 1
    hook=
    if [ -f "${c%.c}.s" ]; then
        # shellcheck disable=SC2086 # the option is a word, or none
        "$BIN/ca65" $ASMODEL -o "$W/$b-s.o" "${c%.c}.s" >>"$W/$b.log" 2>&1 || return 1
        hook=$W/$b-s.o
    fi
    "$BIN/ld65" -C "$R/lib/$CFGNAME.cfg" -o "$i" "$W/$b.o" ${hook:+"$hook"} "$@" "$R/lib/$LIBNAME.lib" \
        >>"$W/$b.log" 2>&1
}

# run NAME.c IMAGE OUT: 0 if IMAGE, run by the monitor with NAME.keys typed, if there is one ("\r" as Return), came
# back to it; what it printed on COM1 in OUT
run() {
    keys=
    [ -f "${1%.c}.keys" ] && keys=$(cat "${1%.c}.keys")
    "$W/build/oo2run" "$OOE/oo2/0.9" "$2" 10 ${keys:+"$keys"} >"$3" 2>"$3.err"
}

ASMODEL=
[ "$LIBNAME" = oo2-large ] && ASMODEL="-D __OOCC_LARGE__=1"
pass=0
fail=0
for t in "$R"/test/oo2/c/*.c "$R"/test/oocc/lean/*.c; do
    n=$(basename "$t" .c)
    [ "$t" != "$R/test/oocc/lean/unclosed.c" ] || continue
    if [ ! -f "${t%.c}.out" ]; then echo "$n: no $n.out"; fail=$((fail + 1)); continue; fi
    if ! build "$t" "$W/$n.bin"; then
        echo "$n: didn't build: $(grep -i -m1 error "$W/$n.log")"; fail=$((fail + 1)); continue
    fi
    if ! run "$t" "$W/$n.bin" "$W/$n.com1"; then
        echo "$n: didn't return to the monitor: $(cat "$W/$n.com1.err")"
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
# The large model's nested copy against a stub in the data bank: it must fail (it returns, with another message)
if [ "$LIBNAME" = oo2-large ]; then
    "$BIN/ca65" -o "$W/farmove_a.o" "$R/test/oocc/measure/farmove_a.s"
    if ! build "$R/test/oo2/c/nested.c" "$W/nested-a.bin" "$W/farmove_a.o"; then
        echo "FAIL: nested.c didn't build with a data-bank stub: $(grep -i -m1 error "$W/nested.log")"
        fail=$((fail + 1))
    elif run "$R/test/oo2/c/nested.c" "$W/nested-a.bin" "$W/nested-a.com1" &&
        cmp -s "$W/nested-a.com1" "$R/test/oo2/c/nested.out"; then
        echo "FAIL: nested.c passed with a memcpy whose stub is in the data bank: the check can't fail"
        fail=$((fail + 1))
    fi
fi
rm -rf "$W"
echo "OO-2 library tests: $pass passed, $fail failed"
[ "$fail" -eq 0 ]

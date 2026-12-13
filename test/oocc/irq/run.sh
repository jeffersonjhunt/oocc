#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc: an interrupt handler whose callee keeps values in r4-r7 (-O's PromoteSlots, plans/r0-loop.md), interrupting
# code that keeps its own there, under run816 --irq, in both data models (spec/abi-65816.md sections 5 and 8).
# irqdp.c is linked with stub.s (section 8's stub, its address from the labels given to run816 --irq-handler) and the
# model's library, and must exit 42: the uninterrupted result the host's, the interrupted one the same, and at least
# 10 interrupts. The period, 100,000 cycles, is well above the handler's time (two mix() calls of 32 bytes: about
# 21,000 cycles, -O or not), so the program always goes on. Three stubs, in each model (review F2):
# - its own direct page (section 8's stub): must pass. Guards that a handler's r0-r7 aren't the interrupted code's.
# - SHARED_D: the handler on the interrupted code's direct page, r0-r3 not kept: must fail (the check can fail: the
#   interrupted code's scratch is lost).
# - SHARED_D with SAVE_R03: the same page, r0-r3 kept by the stub and r4-r7 not: must pass. Guards the callee-saved
#   rule itself: with -O, chk() keeps its values in r4-r7, and the handler's callee mix() keeps its own there, so
#   the interrupted values survive only if mix() puts them back (a handler that changes one of r4-r7 and doesn't
#   put it back fails here, and not with the first stub).
#
# Usage: test/oocc/irq/run.sh RUN816 BINDIR
# OOCC_OPT: options given to irqdp.c's compile, "-O" for the optimizer's run
# OOCC_MODEL: medium or large, to run that model's alone (ci/check.sh runs each model's as a step of its own); unset,
# both
set -e
case ${OOCC_MODEL:-} in
    "") MODELS="medium large" ;;
    medium | large) MODELS=$OOCC_MODEL ;;
    *) echo "$0: OOCC_MODEL is medium or large, not '$OOCC_MODEL'" >&2; exit 2 ;;
esac
[ $# -eq 2 ] || { echo "usage: $0 RUN816 BINDIR" >&2; exit 2; }
RUN816=$1
BIN=$2
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../../.." && pwd)
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-irq.XXXXXX")
trap 'rm -rf "$W"' EXIT
pass=0
fail=0

# build MODEL NAME [CA65 OPTIONS]: irqdp.c and stub.s as NAME.bin, and its labels
build() {
    case $1 in
        medium) model= ; asm= ; lib=oocc-medium ; cfg=run816 ;;
        large) model="--model large" ; asm="-D __OOCC_LARGE__=1" ; lib=oocc-large ; cfg=run816-large ;;
    esac
    n=$2
    shift 2
    [ -f "$R/lib/$lib.lib" ] || { echo "no lib/$lib.lib: build it with make lib" >&2; return 1; }
    # shellcheck disable=SC2086 # options are words
    "$BIN/cc65" $model $OOCC_OPT -o "$W/$n.s" "$H/irqdp.c" &&
        "$BIN/ca65" -o "$W/$n.o" "$W/$n.s" &&
        "$BIN/ca65" $asm "$@" -o "$W/$n-stub.o" "$H/stub.s" &&
        "$BIN/ld65" -C "$R/lib/$cfg.cfg" -Ln "$W/$n.lbl" -o "$W/$n.bin" "$W/$n.o" "$W/$n-stub.o" "$R/lib/$lib.lib"
}

# run NAME: run816's exit code for NAME.bin, interrupted every 100,000 cycles
run() {
    handler=$(sed -n 's/^al 0*\([0-9A-Fa-f]*\) \.irq_stub$/\1/p' "$W/$1.lbl")
    [ -n "$handler" ] || { echo "$1: no irq_stub in the labels"; return 1; }
    set +e
    "$RUN816" -x 100000000 --irq 100000 --irq-every 100000 --irq-handler "$handler" "$W/$1.bin" >"$W/$1.out" 2>&1
    rc=$?
    set -e
    return $rc
}

for m in $MODELS; do
    if build $m "irq-$m"; then
        rc=0
        run "irq-$m" || rc=$?
        if [ $rc -eq 42 ]; then
            pass=$((pass + 1))
        else
            echo "FAIL: irqdp.c, $m model: exit $rc, not 42 $(cat "$W/irq-$m.out")"
            fail=$((fail + 1))
        fi
    else
        echo "FAIL: irqdp.c, $m model, didn't build"
        fail=$((fail + 1))
    fi
    # the same page, r0-r3 kept by the stub: r4-r7 by the callee-saved rule
    if build $m "save03-$m" -D SHARED_D -D SAVE_R03; then
        rc=0
        run "save03-$m" || rc=$?
        if [ $rc -eq 42 ]; then
            pass=$((pass + 1))
        else
            echo "FAIL: irqdp.c, $m model, on the interrupted code's direct page with r0-r3 kept: exit $rc, not 42"
            fail=$((fail + 1))
        fi
    else
        echo "FAIL: irqdp.c with SHARED_D and SAVE_R03, $m model, didn't build"
        fail=$((fail + 1))
    fi
    # the must-fail: the handler on the interrupted code's direct page
    if build $m "shared-$m" -D SHARED_D; then
        rc=0
        run "shared-$m" || rc=$?
        if [ $rc -eq 42 ]; then
            echo "FAIL: irqdp.c with a stub that shares D passed ($m model): the check can't fail"
            fail=$((fail + 1))
        fi
    else
        echo "FAIL: irqdp.c with SHARED_D, $m model, didn't build"
        fail=$((fail + 1))
    fi
done
echo "irq ($MODELS): $pass passed, $fail failed"
[ $fail -eq 0 ]

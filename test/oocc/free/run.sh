#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc: the freestanding library (lib/oocc-free-<model>.lib; plans/oodos-kernel-asks.md, ask 1; spec/abi-65816.md
# 9.7) under run816, in images with no crt0: entry.s, free.c and the library, nothing else, linked by
# free-<model>.cfg.
#
# - free: every routine in the library called and checked, with D on a page of its own and DBR the data bank
#   (bank 3; in MEDIUM, 0), sources and destinations in different banks (in MEDIUM, windows of bank 0: free.c says
#   what); exit 0, else the failed check's
#   number (below 250), or entry.s's guards': 250 if bank 0's page 0 or the direct page's bytes past the 64 C has
#   were written, 251 if the data bank's bytes below RODATA were (scratch reached through DBR; LARGE's alone), 252 if
#   r0 never was (scratch not reached through D). With exit 0 it must also say how many checks passed, more than 0.
# - irq: free.c -D IRQTEST, a long memcpy between banks (40,000 bytes; 7,744 in MEDIUM) under run816 --irq
#   --irq-every, whose handler
#   (entry.s's irq, run816 --irq-handler) calls memcpy, memmove and memset and checks them; the long copy is
#   checked after, and at least one interrupt must have come in the middle of a move (it says how many came, and
#   how many in a move: both more than 0). The period's margin, measured both ways (-O and not): the handler takes
#   between 10,000 and 14,000 cycles, so a period of 10,000 never lets the copy go on (a livelock), and 14,000 and
#   up pass; 30,000 is used. A slower handler would show as run816's timeout (254), a failure, never a false pass.
#   MEDIUM's handler is quicker, and its shorter copy is interrupted at least once at the same period.
#
# Usage: test/oocc/free/run.sh RUN816 BINDIR
# OOCC_OPT: options given to free.c's compile, "-O" for the optimizer's run
# OOCC_MODEL: the model (spec/abi-65816.md 9.1): medium, the default, or large
set -e
case ${OOCC_MODEL:-medium} in
    medium) MODEL= ; ASMODEL= ;;
    large) MODEL="--model large" ; ASMODEL="-D __OOCC_LARGE__=1" ;;
    *) echo "$0: OOCC_MODEL is medium or large, not '$OOCC_MODEL'" >&2; exit 2 ;;
esac
M=${OOCC_MODEL:-medium}
[ $# -eq 2 ] || { echo "usage: $0 RUN816 BINDIR" >&2; exit 2; }
RUN816=$1
BIN=$2
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../../.." && pwd)
LIB=$R/lib/oocc-free-$M.lib
[ -f "$LIB" ] || { echo "no lib/oocc-free-$M.lib: build it with make lib" >&2; exit 2; }
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-free.XXXXXX")
trap 'rm -rf "$W"' EXIT
pass=0
fail=0
ok() { pass=$((pass + 1)); }
bad() { echo "FAIL: $*"; fail=$((fail + 1)); }

# shellcheck disable=SC2086 # ASMODEL is words
"$BIN/ca65" $ASMODEL -o "$W/entry.o" "$H/entry.s"

# build NAME [CC65 OPTIONS]: free.c as NAME.bin, and its labels
build() {
    n=$1
    shift
    # shellcheck disable=SC2086 # options are words
    "$BIN/cc65" $MODEL $OOCC_OPT -I "$R/include" -W error "$@" -o "$W/$n.s" "$H/free.c" &&
        "$BIN/ca65" -o "$W/$n.o" "$W/$n.s" &&
        "$BIN/ld65" -C "$H/free-$M.cfg" -Ln "$W/$n.lbl" -o "$W/$n.bin" "$W/entry.o" "$W/$n.o" "$LIB"
}

# run NAME [RUN816 OPTIONS]: NAME.bin exits 0 and prints a line matching $want
run() {
    n=$1
    shift
    set +e
    "$RUN816" -x 100000000 "$@" "$W/$n.bin" >"$W/$n.out" 2>&1
    rc=$?
    set -e
    cat "$W/$n.out"
    if [ $rc -ne 0 ]; then
        bad "$n: exit $rc"
    elif grep -Eq "$want" "$W/$n.out"; then
        ok
    else
        bad "$n: exit 0, but its output isn't /$want/"
    fi
}

if build free; then
    want='^free: [1-9][0-9]* checks passed$'
    run free
else
    bad "free.c doesn't build"
fi

if build irq -D IRQTEST; then
    handler=$(sed -n 's/^al 0*\([0-9A-Fa-f]*\) \.irq$/\1/p' "$W/irq.lbl")
    if [ -n "$handler" ]; then
        want='^free irq: [1-9][0-9]* interrupts, [1-9][0-9]* in a move, their checks passed$'
        run irq --irq 0 --irq-every 30000 --irq-handler "$handler"
    else
        bad "irq: no handler's address in the labels"
    fi
else
    bad "free.c -D IRQTEST doesn't build"
fi

echo "free ($M): $pass passed, $fail failed"
[ $fail -eq 0 ]

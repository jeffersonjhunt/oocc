#!/bin/sh
# oocc: the freestanding library (lib/native816-free-large.lib; plans/oodos-kernel-asks.md, ask 1; spec/abi-65816.md
# 9.7) under run816, in images with no crt0: entry.s, free.c and the library, nothing else, linked by free.cfg.
#
# - free: every routine in the library called and checked, with D on a page of its own and DBR the data bank
#   (bank 3), sources and destinations in different banks (free.c says what); exit 0, else the failed check's
#   number, or 250 if bank 0's page 0 or the direct page's bytes past the 64 C has were written.
# - irq: free.c -D IRQTEST, a 40,000-byte memcpy between banks under run816 --irq --irq-every, whose handler
#   (entry.s's irq, run816 --irq-handler) calls memcpy, memmove and memset and checks them; the long copy is
#   checked after, and at least one interrupt must have come in the middle of a move. The period is longer than
#   the handler takes, unoptimised, so the copy goes on between interrupts.
#
# Usage: test/oocc/free/run.sh RUN816 BINDIR
# OOCC_OPT: options given to free.c's compile, "-O" for the optimizer's run
set -e
[ $# -eq 2 ] || { echo "usage: $0 RUN816 BINDIR" >&2; exit 2; }
RUN816=$1
BIN=$2
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../../.." && pwd)
LIB=$R/lib/native816-free-large.lib
[ -f "$LIB" ] || { echo "no lib/native816-free-large.lib: build it with make -C libsrc native816" >&2; exit 2; }
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-free.XXXXXX")
trap 'rm -rf "$W"' EXIT
pass=0
fail=0
ok() { pass=$((pass + 1)); }
bad() { echo "FAIL: $*"; fail=$((fail + 1)); }

"$BIN/ca65" -o "$W/entry.o" "$H/entry.s"

# build NAME [CC65 OPTIONS]: free.c as NAME.bin, and its labels
build() {
    n=$1
    shift
    # shellcheck disable=SC2086 # options are words
    "$BIN/cc65" --native816 --data-model large $OOCC_OPT -W error "$@" -o "$W/$n.s" "$H/free.c" &&
        "$BIN/ca65" -o "$W/$n.o" "$W/$n.s" &&
        "$BIN/ld65" -C "$H/free.cfg" -Ln "$W/$n.lbl" -o "$W/$n.bin" "$W/entry.o" "$W/$n.o" "$LIB"
}

# run NAME [RUN816 OPTIONS]: NAME.bin exits 0
run() {
    n=$1
    shift
    set +e
    "$RUN816" -x 100000000 "$@" "$W/$n.bin" >"$W/$n.out" 2>&1
    rc=$?
    set -e
    cat "$W/$n.out"
    [ $rc -eq 0 ] && ok || bad "$n: exit $rc"
}

if build free; then
    run free
else
    bad "free.c doesn't build"
fi

if build irq -D IRQTEST; then
    handler=$(sed -n 's/^al 0*\([0-9A-Fa-f]*\) \.irq$/\1/p' "$W/irq.lbl")
    if [ -n "$handler" ]; then
        run irq --irq 0 --irq-every 30000 --irq-handler "$handler"
    else
        bad "irq: no handler's address in the labels"
    fi
else
    bad "free.c -D IRQTEST doesn't build"
fi

echo "free: $pass passed, $fail failed"
[ $fail -eq 0 ]

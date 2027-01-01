#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc#293: -muldiv, the NorthBridge's multiply and divide unit, under run816 with the OO-2's north bridge
# (--chipset), in a model:
# - muldiv_matches_soft: ops.c, with calls.s, built plain (the software helpers) and with -muldiv (the compiler's
#   inline stores and loads, and lib/muldiv.lib's helpers), each run on revision 7's bridge: both exit 0, and their
#   outputs, a line for each class of operation (16, 32 and 64 bits; signed and unsigned; multiply, divide and
#   modulo; a variable's operand and a constant's; the helpers called; a divisor of 0 among the operands) and
#   printf's line, are the same. Guards: a -muldiv build giving another result than the software helpers for any of
#   them. The -muldiv link must have taken lib/muldiv.lib's helpers and no rt816 of the model's library.
# - muldiv_needs_rev7 (its run816 half; test/oodos/threads.sh has it on OODOS, on kit 0.16): the -muldiv build on
#   revision 6's bridge, and on run816 with none, must say "this program needs the NorthBridge multiplier: chipset
#   revision 7 or later" on stderr and exit 1 with nothing on stdout: it stops before main().
#
# Usage: test/oocc/muldiv/run.sh RUN816 BINDIR
# OOCC_OPT: the compiler's options, "-O" for the optimizer's run
# OOCC_MODEL: medium or large, that model's alone; unset, both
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
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-muldiv.XXXXXX")
trap 'rm -rf "$W"' EXIT
[ -f "$R/lib/muldiv.lib" ] || { echo "no lib/muldiv.lib: build it with make lib" >&2; exit 2; }
MESSAGE="this program needs the NorthBridge multiplier: chipset revision 7 or later"
pass=0
fail=0
ok() { pass=$((pass + 1)); }
bad() { echo "FAIL: $*"; fail=$((fail + 1)); }

# build MODEL NAME [CC65 OPTIONS]: ops.c and calls.s as NAME.bin, and its map; -muldiv links lib/muldiv.lib first
build() {
    case $1 in
        medium) model= ; asm= ; lib=oocc-medium ; cfg=run816 ;;
        large) model="--model large" ; asm="-D __OOCC_LARGE__=1" ; lib=oocc-large ; cfg=run816-large ;;
    esac
    n=$2
    shift 2
    md=
    case " $* " in *" -muldiv "*) md=$R/lib/muldiv.lib ;; esac
    # shellcheck disable=SC2086 # options are words
    "$BIN/cc65" $model $OOCC_OPT "$@" -o "$W/$n.s" "$H/ops.c" &&
        "$BIN/ca65" -o "$W/$n.o" "$W/$n.s" &&
        "$BIN/ca65" $asm -o "$W/$n-calls.o" "$H/calls.s" &&
        "$BIN/ld65" -C "$R/lib/$cfg.cfg" -m "$W/$n.map" -o "$W/$n.bin" "$W/$n.o" "$W/$n-calls.o" $md "$R/lib/$lib.lib"
}

# run NAME [RUN816 OPTIONS]: NAME.bin's exit code; its stdout in NAME.out, its stderr in NAME.err
run() {
    n=$1
    shift
    set +e
    "$RUN816" -x 2000000000 "$@" "$W/$n.bin" >"$W/$n.out" 2>"$W/$n.err"
    rc=$?
    set -e
    return $rc
}

for m in $MODELS; do
    t="$m${OOCC_OPT:+ $OOCC_OPT}"
    if ! build "$m" soft-$m || ! build "$m" md-$m -muldiv; then
        bad "muldiv_matches_soft ($t): the build"
        continue
    fi
    # the -muldiv link: muldiv.lib's helpers, none of the model's library's
    if grep -q 'muldiv\.lib(rt816\.o)' "$W/md-$m.map" && grep -q 'muldiv\.lib(rt816ll\.o)' "$W/md-$m.map" &&
        ! grep -q "$lib\.lib(rt816" "$W/md-$m.map"; then
        ok
    else
        bad "muldiv_matches_soft ($t): the -muldiv link didn't take lib/muldiv.lib's helpers alone"
    fi
    if run soft-$m --chipset 7 && run md-$m --chipset 7; then
        if [ -s "$W/soft-$m.out" ] && cmp -s "$W/soft-$m.out" "$W/md-$m.out"; then
            ok
            echo "muldiv_matches_soft ($t): $(wc -l <"$W/md-$m.out") lines the same"
        else
            bad "muldiv_matches_soft ($t): the outputs differ (soft, then -muldiv):"
            diff "$W/soft-$m.out" "$W/md-$m.out" || true
        fi
    else
        bad "muldiv_matches_soft ($t): a run failed: soft $(cat "$W/soft-$m.err"), -muldiv $(cat "$W/md-$m.err")"
    fi
    # muldiv_needs_rev7: revision 6's bridge, and none
    for c in "--chipset 6" ""; do
        # shellcheck disable=SC2086 # options are words
        if run md-$m $c; then rc=0; else rc=$?; fi
        if [ $rc -eq 1 ] && [ ! -s "$W/md-$m.out" ] && [ "$(cat "$W/md-$m.err")" = "$MESSAGE" ]; then
            ok
        else
            bad "muldiv_needs_rev7 ($t, run816 ${c:-with no bridge}): exit $rc, stdout $(head -c 200 "$W/md-$m.out"), stderr $(head -c 200 "$W/md-$m.err")"
        fi
    done
done
echo "muldiv: $pass passed, $fail failed"
[ $fail -eq 0 ]

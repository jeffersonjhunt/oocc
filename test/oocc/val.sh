#!/bin/sh
# oocc C1(e1): test/val natively. Every program in test/val is compiled with cc65 --native816, linked with
# lib/native816.lib, and run in run816, and must exit 0, as it does on the 6502; but for those listed below, each
# for its reason (plans/c1e-libc.md: answer 3 allows three reasons; the owner ruled on the others). Each runs in a
# folder of its own, stdin from /dev/null (C1(e2): files lead to the host's, plans/c1e2-hostio.md). The list must
# be exact: a listed program not in test/val fails the run. Every program to run must report; an empty run
# fails; and the last check shows a nonzero exit is caught. The programs run in parallel.
#
# Usage: test/oocc/val.sh RUN816 BINDIR
# OOCC_OPT: options given to every native compile here, "-O" for the optimizer's run (C3(c), plans/c3-optimiser.md
# answer 2); empty, the compiler's own code.
set -e
# OOCC_MODEL: the data model (C4(c), spec/abi-65816.md section 9): small, the default, or large, which compiles
# with --data-model large and links lib/native816-large.lib by native816-large.cfg
case ${OOCC_MODEL:-small} in
    small) MODEL= ; LIBNAME=native816 ;;
    large) MODEL="--data-model large" ; LIBNAME=native816-large ;;
    *) echo "$0: OOCC_MODEL is small or large, not '$OOCC_MODEL'" >&2; exit 2 ;;
esac

# run FILE: 0 if FILE built natively and exited 0 in run816; otherwise 1, and the reason on stdout
run() {
    n=$(basename "$1" .c)
    "$BIN/cc65" --native816 $MODEL $OOCC_OPT -I "$R/include/native816" -o "$W/$n.s" "$1" >"$W/$n.log" 2>&1 &&
    "$BIN/ca65" -o "$W/$n.o" "$W/$n.s" >>"$W/$n.log" 2>&1 &&
    "$BIN/ld65" -C "$R/lib/$LIBNAME.cfg" -o "$W/$n.bin" "$W/$n.o" "$R/lib/$LIBNAME.lib" >>"$W/$n.log" 2>&1 ||
        { echo "$n: didn't build: $(grep -i -m1 'error' "$W/$n.log")"; return 1; }
    # In a folder of its own (a program's files go there), stdin from /dev/null
    rm -rf "$W/run.$n"
    mkdir "$W/run.$n"
    set +e
    (cd "$W/run.$n" && "$RUN816" -x 400000000 "../$n.bin" </dev/null >"../$n.out" 2>&1)
    rc=$?
    set -e
    [ "$rc" -eq 0 ] || { echo "$n: exit $rc, expected 0: $(tail -c 160 "$W/$n.out" | tr '\n' '|')"; return 1; }
}

# One program, for xargs: "val.sh --one RUN816 BINDIR REPO WORKDIR FILE"; its line goes in WORKDIR/results
if [ "$1" = "--one" ]; then
    RUN816=$2
    BIN=$3
    R=$4
    W=$5
    if out=$(run "$6"); then
        echo "PASS $(basename "$6" .c)" >>"$W/results"
    else
        echo "FAIL $out" >>"$W/results"
    fi
    exit 0
fi
# why NAME, one of LARGE_MODEL below, fails in the large model: its exit code, a space, and a line of what it prints
# (or nothing), as measured; plain and with -O alike
model_fails() {
    case $1 in
        bzero) echo "1 " ;;                     # one check fails: p1, from __AX__, in bank 0
        pptest3) echo "254 " ;;                 # the misread %s pointer: strlen runs to the cycle limit
        void-size1) echo "1 " ;;                # its sizeof check
        lib_common_malloc) echo "1 malloc (61000) returned something" ;;
        *) echo "none" ;;
    esac
}

# One listed program of the large model's, for xargs: "val.sh --stale RUN816 BINDIR REPO WORKDIR KIND FILE", KIND
# "size" (it must still overflow a bank) or "model" (it must still fail as model_fails says); a line in
# WORKDIR/stale if it doesn't
if [ "$1" = "--stale" ]; then
    RUN816=$2
    BIN=$3
    R=$4
    W=$5
    n=$(basename "$7" .c)
    if [ "$6" = size ]; then
        out=$(run "$7") || true
        case "$out" in
            *"didn't build"*) grep -q "overflows memory area" "$W/$n.log" ||
                echo "$n: listed as larger than a bank in the large model, but fails otherwise: $out" >>"$W/stale" ;;
            *) echo "$n: listed as larger than a bank in the large model, but it fits: take it off" >>"$W/stale" ;;
        esac
    elif out=$(run "$7"); then
        echo "$n: listed as failing in the large model, but it passes: take it off" >>"$W/stale"
    else
        why=$(model_fails "$n")
        code=${why%% *}
        text=${why#* }
        case "$out" in
            *"didn't build"*) ok=no ;;
            *": exit $code, expected 0"*) ok=yes ;;
            *) ok=no ;;
        esac
        if [ "$ok" = yes ] && [ -n "$text" ] && ! grep -qF "$text" "$W/$n.out"; then
            ok=no
        fi
        [ "$ok" = yes ] ||
            echo "$n: listed as failing in the large model with exit $code${text:+ and \"$text\"}, but: $out" \
                >>"$W/stale"
    fi
    exit 0
fi

# The lists of programs not run, for the model (LIBNAME) and OOCC_OPT
lists() {
    # Not run natively, by program:
    # - answer 3 (i): inline 6502 assembly, or cc65's 6502 routines (the decompressors, callax):
    ASM6502="booltrans bug2748 bug2811 bug897 optimizer-bug-pr2262 optshift pr2951 shift-test
    lz4 lzsa1 lzsa2 zx02 zx02_fast jmp-callax"
    # - answer 3 (ii): computed goto; calls wrapped by #pragma wrapped-call:
    GOTO_WRAP="bug1209-ind-goto-rev bug1211-ice-move-refs-1 computedgoto trampoline trampoline-params
    trampoline-varargs"
    # - answer 3 (iii): conversions between function and data pointers:
    FNPTR="nullptr"
    # - answer 7: the test is wrong (UPSTREAM-BUGS.md): lib_common_strrchr expects cc65's strrchr(s, 0) to give
    #   NULL, against C; lib_common_strlen and lib_common_strnlen read a byte they never wrote, $FF in sim65:
    WRONG="lib_common_strrchr lib_common_strlen lib_common_strnlen"
    # - answer 8: data in the 6502's zero page (#pragma bss-name or data-name "ZEROPAGE"):
    ZP="bss-name bug2207 bug2608"
    # - answer 9: more code from one file than a bank holds unoptimised (compare-rev12 fits from C3(b)); with -O
    #   (C3(c)) they fit, and run (only for the word -O itself: -Oi, -Or and -Os leave them out, as before):
    BIG="compare-rev31 compare-rev32"
    case " $OOCC_OPT " in *" -O "*) BIG= ;; esac
    # - answer 10: cc65's classification of DEL and of 128 to 255, its targets' character sets', not C's:
    CTYPE="lib_common_ctype"
    # - C4(c), the owner's answer "a" (plans/c4-large-data.md), the large model only. Each is still compiled, and run
    #   unless it doesn't link, so a stale entry fails the run: one of LARGE_BIG that links, or one of LARGE_MODEL
    #   that passes.
    #   - one file's code larger than the large model's code bank (bank 1, native816-large.cfg), by the measured
    #     overflow: unoptimised, compare-rev12 by 565 bytes (compare-rev31 and compare-rev32, BIG above, overflow
    #     by 4,899 and 9,939); with -O, compare-rev32 by 2,714. compare-rev34 and compare-rev51 fit from C4(e)
    #     (static arrays indexed through DBR):
    #   - what the test assumes of the small model: bzero sets a pointer from __AX__, 16 bits, so its bank is 0
    #     (spec/abi-65816.md 9.5); pptest3 passes a pointer for %d, which is undefined, and %s then reads a pointer
    #     out of line, into an unmapped bank; void-size1 expects 2-byte pointers; lib_common_malloc expects
    #     malloc(61000) to fail, but the large model's heap is a bank of its own. Each must fail as model_fails
    #     (above) records, or the run fails:
    LARGE_BIG=
    LARGE_MODEL=
    if [ "$LIBNAME" = native816-large ]; then
        LARGE_BIG="compare-rev12"
        case " $OOCC_OPT " in *" -O "*) LARGE_BIG="compare-rev32" ;; esac
        LARGE_MODEL="bzero pptest3 void-size1 lib_common_malloc"
    fi
}

# The lists with their reasons, for test/oodos/suites.sh (C6(b)), which runs test/val under OODOS with these skips:
# "val.sh --skips" prints a line a program for OOCC_MODEL and OOCC_OPT: its name, its kind, and why. The kind is
# "skip" (not built), or the stale check's "size" (it must still overflow) or "model" (it must still fail as
# model_fails says)
if [ "$1" = "--skips" ]; then
    lists
    for n in $ASM6502; do echo "$n skip answer 3 (i): inline 6502 assembly, or cc65's 6502 routines"; done
    for n in $GOTO_WRAP; do echo "$n skip answer 3 (ii): computed goto, or a call wrapped by #pragma wrapped-call"; done
    for n in $FNPTR; do echo "$n skip answer 3 (iii): a conversion between function and data pointers"; done
    for n in $WRONG; do echo "$n skip answer 7: the test is wrong (UPSTREAM-BUGS.md)"; done
    for n in $ZP; do echo "$n skip answer 8: data in the 6502's zero page"; done
    for n in $BIG; do echo "$n skip answer 9: more code from one file than a bank holds unoptimised"; done
    for n in $CTYPE; do echo "$n skip answer 10: cc65's classification of DEL and 128 to 255"; done
    for n in $LARGE_BIG; do echo "$n size C4(c): its code is larger than a code bank in the large model"; done
    for n in $LARGE_MODEL; do
        w=$(model_fails "$n")
        t=${w#* }
        echo "$n model C4(c): it assumes the small model, and exits ${w%% *}${t:+, saying \"$t\"}"
    done
    exit 0
fi
# "val.sh --model-fails NAME": model_fails's line for NAME, for the same
if [ "$1" = "--model-fails" ]; then
    model_fails "$2"
    exit 0
fi

[ $# -eq 2 ] || { echo "usage: $0 RUN816 BINDIR" >&2; exit 2; }
RUN816=$1
BIN=$2
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../.." && pwd)
VAL=$R/test/val
[ -f "$R/lib/$LIBNAME.lib" ] && [ -f "$R/lib/$LIBNAME.cfg" ] ||
    { echo "no lib/$LIBNAME.lib: build it with make -C libsrc native816" >&2; exit 2; }
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-val.XXXXXX")

lists
SKIP=" $(echo $ASM6502 $GOTO_WRAP $FNPTR $WRONG $ZP $BIG $CTYPE $LARGE_BIG $LARGE_MODEL) "

fail=0
skipped=0
: >"$W/list"
for f in "$VAL"/*.c; do
    n=$(basename "$f" .c)
    case "$SKIP" in
        *" $n "*) skipped=$((skipped + 1)) ;;
        *) echo "$f" >>"$W/list" ;;
    esac
done
for n in $SKIP; do
    if [ ! -f "$VAL/$n.c" ]; then
        echo "FAIL: $n is listed as not run, but isn't in test/val"
        fail=$((fail + 1))
    fi
done
: >"$W/results"
xargs -P "$(nproc 2>/dev/null || echo 4)" -n 1 sh "$0" --one "$RUN816" "$BIN" "$R" "$W" <"$W/list"
# The large model's listed programs must still fail as listed
: >"$W/stale"
for n in $LARGE_BIG; do echo "size $VAL/$n.c"; done >"$W/stalelist"
for n in $LARGE_MODEL; do echo "model $VAL/$n.c"; done >>"$W/stalelist"
# (xargs runs its command once on empty input: the small model has none)
[ ! -s "$W/stalelist" ] ||
    xargs -P "$(nproc 2>/dev/null || echo 4)" -n 2 sh "$0" --stale "$RUN816" "$BIN" "$R" "$W" <"$W/stalelist"
sed 's/^/FAIL: /' "$W/stale"
fail=$((fail + $(wc -l <"$W/stale")))
pass=$(grep -c '^PASS ' "$W/results" || true)
grep '^FAIL ' "$W/results" | sed 's/^FAIL //' | sort || true
fail=$((fail + $(grep -c '^FAIL ' "$W/results" || true)))
if [ "$(wc -l <"$W/results")" -ne "$(wc -l <"$W/list")" ]; then
    echo "FAIL: $(wc -l <"$W/list") programs to run, but $(wc -l <"$W/results") reported"
    fail=$((fail + 1))
fi
if [ "$pass" -eq 0 ]; then
    echo "FAIL: no test/val program ran"
    fail=$((fail + 1))
fi
printf 'int main(void) { return 3; }\n' > "$W/three.c"
if run "$W/three.c" >/dev/null; then
    echo "FAIL: a program exiting 3 passed: the check can't fail"
    fail=$((fail + 1))
fi
rm -rf "$W"
echo "native 65816 test/val programs: $pass passed, $fail failed, $skipped not run (listed)"
[ "$fail" -eq 0 ]

#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc C1(e2): test/corpus/ref natively, as upstream ran it on the 6502 (cc65's test/ref/Makefile): each program is
# built by the host's gcc with upstream's flags and run, giving the reference output, and built with cc65 --native816,
# linked with lib/native816.lib and run in run816; the two standard outputs must be equal (test/corpus/isequal.c, as
# upstream compares them) and the native run must exit 0. Each run is in a folder of its own holding copies of
# test/corpus/ref's input files (*.in), with stdin from /dev/null, so nothing is written in the tree
# (plans/c1e2-hostio.md, answer 1). The programs listed below are not run, each for its reason; the list must be
# exact. An empty run fails, and a native output with a line changed must be caught.
#
# Usage: test/oocc/ref.sh RUN816 BINDIR
# OOCC_OPT: options given to every native compile here, "-O" for the optimizer's run (C3(c), plans/c3-optimiser.md
# answer 2); empty, the compiler's own code.
set -e
# cc65's test/ref/Makefile's CFLAGS
GCCFLAGS="-std=gnu17 -O2 -Wall -W -Wextra -funsigned-char -fwrapv -fno-strict-overflow -Wno-error=implicit-int
-Wno-error=int-conversion"
# OOCC_MODEL: the data model (C4(c), spec/abi-65816.md section 9): small, the default, or large, which compiles
# with --data-model large and links lib/native816-large.lib by native816-large.cfg
case ${OOCC_MODEL:-small} in
    small) MODEL= ; LIBNAME=native816 ;;
    large) MODEL="--data-model large" ; LIBNAME=native816-large ;;
    *) echo "$0: OOCC_MODEL is small or large, not '$OOCC_MODEL'" >&2; exit 2 ;;
esac

# run FILE: 0 if FILE's native output equals gcc's; otherwise 1, and the reason on stdout
run() {
    n=$(basename "$1" .c)
    d=$W/$n
    rm -rf "$d"
    mkdir -p "$d/host" "$d/native"
    for i in "$REF"/*.in; do
        [ -f "$i" ] && cp "$i" "$d/host/" && cp "$i" "$d/native/"
    done
    # shellcheck disable=SC2086 # GCCFLAGS are words
    "$HOSTCC" $GCCFLAGS -o "$d/host.exe" "$1" >"$d/gcc.log" 2>&1 ||
        { echo "$n: gcc didn't build it: $(grep -m1 'error' "$d/gcc.log")"; return 1; }
    (cd "$d/host" && "../host.exe" </dev/null >"../ref.txt" 2>/dev/null) ||
        { echo "$n: gcc's reference exited $?, so its output can't be trusted"; return 1; }
    "$BIN/cc65" --native816 $MODEL $OOCC_OPT -I "$R/include/native816" -o "$d/$n.s" "$1" >"$d/cc.log" 2>&1 &&
    "$BIN/ca65" -o "$d/$n.o" "$d/$n.s" >>"$d/cc.log" 2>&1 &&
    "$BIN/ld65" -C "$R/lib/$LIBNAME.cfg" -o "$d/$n.bin" "$d/$n.o" "$R/lib/$LIBNAME.lib" >>"$d/cc.log" 2>&1 ||
        { echo "$n: didn't build natively: $(grep -i -m1 'error' "$d/cc.log")"; return 1; }
    set +e
    (cd "$d/native" && "$RUN816" -x 400000000 "../$n.bin" </dev/null >"../out.txt" 2>"../err.txt")
    rc=$?
    set -e
    [ "$rc" -eq 0 ] || { echo "$n: exit $rc, expected 0: $(tail -c 160 "$d/err.txt" | tr '\n' '|')"; return 1; }
    "$ISEQUAL" "$d/out.txt" "$d/ref.txt" >/dev/null 2>&1 ||
        { echo "$n: output differs from gcc's: $(diff "$d/ref.txt" "$d/out.txt" | head -3 | tr '\n' '|')"; return 1; }
}

# One program, for xargs: "ref.sh --one RUN816 BINDIR REPO WORKDIR FILE"; its line goes in WORKDIR/results
if [ "$1" = "--one" ]; then
    RUN816=$2
    BIN=$3
    R=$4
    W=$5
    REF=$R/test/corpus/ref
    HOSTCC=${HOSTCC:-gcc}
    ISEQUAL=$W/isequal
    if out=$(run "$6"); then
        echo "PASS $(basename "$6" .c)" >>"$W/results"
    else
        echo "FAIL $out" >>"$W/results"
    fi
    exit 0
fi

# The lists of programs not run
lists() {
    # Not run natively, by program:
    # - they test cc65's messages, not a program's output (cc65's test/ref/Makefile's CUSTOMSOURCES and ERRORSOURCES):
    #   the 6502 runs checked them, and the messages are the front end's, the same natively:
    MESSAGES="custom-reference custom-reference-error inline-error bug1889-missing-identifier
    bug2312-preprocessor-error"
    # - C1(e)'s answer 3 (iii): conversions between function and data pointers; otccex keeps a function's address in a
    #   size_t and calls through it, the same conversion by another road (plans/c1e2-hostio.md, answer 2):
    FNPTR="cvt otccex"
}

# For test/oodos/suites.sh (C6(b)), which runs test/corpus/ref under OODOS as this does: "ref.sh --skips" prints a
# line a program not run: its name, "skip", and why; "ref.sh --gccflags" the flags gcc builds the references with
if [ "$1" = "--skips" ]; then
    lists
    for n in $MESSAGES; do echo "$n skip it tests cc65's messages, not a program's output"; done
    for n in $FNPTR; do echo "$n skip C1(e)'s answer 3 (iii): a conversion between function and data pointers"; done
    exit 0
fi
if [ "$1" = "--gccflags" ]; then
    echo "$GCCFLAGS"
    exit 0
fi

[ $# -eq 2 ] || { echo "usage: $0 RUN816 BINDIR" >&2; exit 2; }
RUN816=$1
BIN=$2
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../.." && pwd)
REF=$R/test/corpus/ref
[ -f "$R/lib/$LIBNAME.lib" ] && [ -f "$R/lib/$LIBNAME.cfg" ] ||
    { echo "no lib/$LIBNAME.lib: build it with make -C libsrc native816" >&2; exit 2; }
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-ref.XXXXXX")
"${HOSTCC:-gcc}" -O2 -o "$W/isequal" "$R/test/corpus/isequal.c"

lists
SKIP=" $(echo $MESSAGES $FNPTR) "

fail=0
skipped=0
: >"$W/list"
for f in "$REF"/*.c; do
    n=$(basename "$f" .c)
    case "$SKIP" in
        *" $n "*) skipped=$((skipped + 1)) ;;
        *) echo "$f" >>"$W/list" ;;
    esac
done
for n in $SKIP; do
    if [ ! -f "$REF/$n.c" ]; then
        echo "FAIL: $n is listed as not run, but isn't in test/corpus/ref"
        fail=$((fail + 1))
    fi
done
: >"$W/results"
xargs -P "$(nproc 2>/dev/null || echo 4)" -n 1 sh "$0" --one "$RUN816" "$BIN" "$R" "$W" <"$W/list"
pass=$(grep -c '^PASS ' "$W/results" || true)
grep '^FAIL ' "$W/results" | sed 's/^FAIL //' | sort || true
fail=$((fail + $(grep -c '^FAIL ' "$W/results" || true)))
if [ "$(wc -l <"$W/results")" -ne "$(wc -l <"$W/list")" ]; then
    echo "FAIL: $(wc -l <"$W/list") programs to run, but $(wc -l <"$W/results") reported"
    fail=$((fail + 1))
fi
if [ "$pass" -eq 0 ]; then
    echo "FAIL: no test/corpus/ref program ran"
    fail=$((fail + 1))
fi
# A native output with a line changed must be caught: cf's, which reads cf.in, with its last line altered
if [ -f "$W/cf/out.txt" ] && [ -f "$W/cf/ref.txt" ]; then
    sed '$ s/$/!/' "$W/cf/out.txt" >"$W/cf/bad.txt"
    if "$W/isequal" "$W/cf/bad.txt" "$W/cf/ref.txt" >/dev/null 2>&1; then
        echo "FAIL: an output with a line changed compared equal: the check can't fail"
        fail=$((fail + 1))
    fi
else
    echo "FAIL: cf's outputs are missing, so the must-fail check didn't run"
    fail=$((fail + 1))
fi
rm -rf "$W"
echo "native 65816 test/corpus/ref programs: $pass passed, $fail failed, $skipped not run (listed)"
[ "$fail" -eq 0 ]

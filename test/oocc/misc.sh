#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc C1(f): test/misc natively (plans/c1f-misc.md). Each file is checked as upstream's test/misc/Makefile checks it
# on the 6502, with cc65 --native816: a program run and its output compared with its .ref; programs that must exit 0;
# one that must never end; cc65's messages compared with a .ref; and files that must fail to compile, which pass only
# if the native compiler's first error is the 6502's. The computed-goto files are listed, not run. Every .c in
# test/misc must be placed below: a new one fails the run. Must-fail checks: a changed output line and a changed
# message line are caught.
#
# Usage: test/oocc/misc.sh RUN816 BINDIR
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

[ $# -eq 2 ] || { echo "usage: $0 RUN816 BINDIR" >&2; exit 2; }
RUN816=$1
# absolute, as the runs are made from the work folder (a bare name is looked up in PATH)
case "$RUN816" in */*) RUN816=$(cd "$(dirname "$RUN816")" && pwd)/$(basename "$RUN816") ;; esac
BIN=$(cd "$2" && pwd)
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../.." && pwd)
M=$R/test/misc
[ -f "$R/lib/$LIBNAME.lib" ] && [ -f "$R/lib/$LIBNAME.cfg" ] ||
    { echo "no lib/$LIBNAME.lib: build it with make -C libsrc native816" >&2; exit 2; }
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-misc.XXXXXX")
"${HOSTCC:-gcc}" -O2 -o "$W/isequal" "$R/test/isequal.c"

# Each file's kind, as upstream's Makefile has it; OPTS[name] are the cc65 options upstream gives it
RUNREF="limits"
RUN0="bug1265 bug1768"
ENDLESS="endless"
MESSAGES="bug2515 bug2637 bug2655 flow-do-01 flow-for-01 flow-if-01 flow-if-02 flow-switch-01 flow-switch-02
flow-while-01 flow-while-02 goto"
NOCOMPILE="bug2304-implicit-func struct-by-value sitest pptest2"
# Not run: computed goto, which the native back end refuses (C1(e)'s answer 3 (ii)); upstream expects them to fail
# for reasons of its own, so a native failure proves nothing. Each must still be refused with that error, so the
# listing can't go stale unseen:
GOTO="bug1209-ind-goto-rev-2 bug1209-ind-goto-rev-3 bug1211-ice-move-refs-2"

opts() {
    case "$1" in
        bug1265) echo "--standard c89" ;;
        bug1768) echo "-Werror" ;;
        bug2637) echo "--standard c99" ;;
        bug2304-implicit-func) echo "--standard c89" ;;
        *) echo "" ;;
    esac
}

pass=0
fail=0
skipped=0
no() { echo "$1"; fail=$((fail + 1)); }

# build NAME: the native image W/NAME.bin
build() {
    # shellcheck disable=SC2046 # the options are words
    "$BIN/cc65" --native816 $MODEL $OOCC_OPT -I "$R/include/native816" $(opts "$1") -o "$W/$1.s" "$M/$1.c" >"$W/$1.log" 2>&1 &&
    "$BIN/ca65" -o "$W/$1.o" "$W/$1.s" >>"$W/$1.log" 2>&1 &&
    "$BIN/ld65" -C "$R/lib/$LIBNAME.cfg" -o "$W/$1.bin" "$W/$1.o" "$R/lib/$LIBNAME.lib" >>"$W/$1.log" 2>&1
}

# runs NAME LIMIT: run816's exit code, the output in W/NAME.out
runs() {
    set +e
    (cd "$W" && "$RUN816" -x "$2" "$1.bin" </dev/null >"$1.out" 2>"$1.err")
    rc=$?
    set -e
    return 0
}

for n in $RUNREF; do
    if ! build "$n"; then no "$n: didn't build: $(grep -i -m1 error "$W/$n.log")"; continue; fi
    runs "$n" 200000000
    if [ "$rc" -ne 0 ]; then no "$n: exit $rc"; continue; fi
    if "$W/isequal" "$W/$n.out" "$M/$n.ref" >/dev/null 2>&1; then pass=$((pass + 1)); else no "$n: output differs from $n.ref"; fi
done
for n in $RUN0; do
    if ! build "$n"; then no "$n: didn't build: $(grep -i -m1 'error\|warning' "$W/$n.log")"; continue; fi
    runs "$n" 200000000
    if [ "$rc" -eq 0 ]; then pass=$((pass + 1)); else no "$n: exit $rc, expected 0"; fi
done
for n in $ENDLESS; do
    if ! build "$n"; then no "$n: didn't build"; continue; fi
    runs "$n" 2000000
    # timed out, in its loop: it says so first
    if [ "$rc" -eq 254 ] && grep -qx 'entering endless loop' "$W/$n.out"; then
        pass=$((pass + 1))
    else
        no "$n: exit $rc, expected run816's timeout (254) after 'entering endless loop'"
    fi
done
# messages NAME REF WANT [OPTION...]: cc65's messages for NAME equal to REF, and its exit as upstream's rule wants:
# WANT ok (it compiles) or fails (an error, never a crash)
messages() {
    n=$1
    ref=$2
    want=$3
    shift 3
    # from test/misc, as upstream runs it: the messages name the file as given. goto.c has variables set but never
    # read, so it is compiled without oocc's native warning for them (plans/unused-warn.md): its .ref is upstream's
    # messages. Every other test keeps the warning, so a misfire there shows against its .ref (review M2)
    case "$n" in goto) unset_off="-W -unused-set-var" ;; *) unset_off= ;; esac
    set +e
    (cd "$M" && "$BIN/cc65" --native816 $MODEL $OOCC_OPT -I "$R/include/native816" $unset_off "$@" \
        -o "$W/$n.s" "$n.c" >/dev/null 2>"$W/$n.msg")
    st=$?
    set -e
    case "$want" in
        ok) [ "$st" -eq 0 ] || return 1 ;;
        fails) [ "$st" -ne 0 ] && [ "$st" -lt 128 ] || return 1 ;;
    esac
    "$W/isequal" "$W/$n.msg" "$ref" >/dev/null 2>&1
}
for n in $MESSAGES; do
    case "$n" in
        bug2515)
            # upstream runs it in both modes, against a .ref each; it must fail to compile in both
            if messages "$n" "$M/bug2515.c99.ref" fails --standard c99 && messages "$n" "$M/bug2515.ref" fails; then
                pass=$((pass + 1))
            else
                no "$n: cc65 exited $st, or its messages differ from its .ref"
            fi ;;
        *)
            # shellcheck disable=SC2046 # the options are words
            if messages "$n" "$M/$n.ref" ok $(opts "$n"); then
                pass=$((pass + 1))
            else
                no "$n: cc65 exited $st, or its messages differ from $n.ref"
            fi ;;
    esac
done
for n in $NOCOMPILE; do
    # shellcheck disable=SC2046 # the options are words
    if "$BIN/cc65" --native816 $MODEL $OOCC_OPT -I "$R/include/native816" $(opts "$n") -o "$W/$n.s" "$M/$n.c" >"$W/$n.nat" 2>&1; then
        no "$n: compiled natively; upstream expects it to fail"
        continue
    fi
    # shellcheck disable=SC2046
    "$BIN/cc65" -t sim6502 $(opts "$n") -o "$W/$n.6.s" "$M/$n.c" >"$W/$n.6502" 2>&1 || true
    nat=$(grep -m1 ': Error: ' "$W/$n.nat" || true)
    old=$(grep -m1 ': Error: ' "$W/$n.6502" || true)
    if [ -n "$nat" ] && [ "$nat" = "$old" ]; then
        pass=$((pass + 1))
    else
        no "$n: fails natively with '$nat', the 6502 with '$old'"
    fi
done
for n in $GOTO; do
    skipped=$((skipped + 1))
    if "$BIN/cc65" --native816 $MODEL $OOCC_OPT -I "$R/include/native816" -o "$W/$n.s" "$M/$n.c" >"$W/$n.nat" 2>&1 ||
        ! grep -q "Error: The native 65816 back end can't compile a computed goto yet" "$W/$n.nat"; then
        no "$n: listed for computed goto, but natively it isn't refused for that: $(grep -m1 'Error' "$W/$n.nat")"
    fi
done

# Every .c in test/misc placed
ALL=" $(echo $RUNREF $RUN0 $ENDLESS $MESSAGES $NOCOMPILE $GOTO) "
for f in "$M"/*.c; do
    n=$(basename "$f" .c)
    case "$ALL" in *" $n "*) ;; *) no "$n: in test/misc but not placed in misc.sh" ;; esac
done
for n in $ALL; do
    [ -f "$M/$n.c" ] || no "$n: placed in misc.sh but not in test/misc"
done
[ "$pass" -gt 0 ] || no "no test/misc file passed"

# The checks can fail: a changed output line, and a changed message line
if [ -f "$W/limits.out" ]; then
    sed '1 s/$/!/' "$W/limits.out" >"$W/bad.out"
    if "$W/isequal" "$W/bad.out" "$M/limits.ref" >/dev/null 2>&1; then no "a changed limits output compared equal"; fi
else
    no "limits's output is missing, so the must-fail check didn't run"
fi
sed '1 s/$/!/' "$M/goto.ref" >"$W/bad.ref"
if messages goto "$W/bad.ref" ok; then no "a changed message line compared equal"; fi

rm -rf "$W"
echo "native 65816 test/misc: $pass passed, $fail failed, $skipped not run (listed)"
[ "$fail" -eq 0 ]

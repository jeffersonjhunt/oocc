#!/bin/sh
# oocc C1(f): test/misc natively (plans/c1f-misc.md). Each file is checked as upstream's test/misc/Makefile checks it
# on the 6502, with cc65 --native816: a program run and its output compared with its .ref; programs that must exit 0;
# one that must never end; cc65's messages compared with a .ref; and files that must fail to compile, which pass only
# if the native compiler's first error is the 6502's. The computed-goto files are listed, not run. Every .c in
# test/misc must be placed below: a new one fails the run. Must-fail checks: a changed output line and a changed
# message line are caught.
#
# Usage: test/oocc/misc.sh RUN816 BINDIR
set -e

[ $# -eq 2 ] || { echo "usage: $0 RUN816 BINDIR" >&2; exit 2; }
RUN816=$1
BIN=$(cd "$2" && pwd)
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../.." && pwd)
M=$R/test/misc
[ -f "$R/lib/native816.lib" ] && [ -f "$R/lib/native816.cfg" ] ||
    { echo "no lib/native816.lib: build it with make -C libsrc native816" >&2; exit 2; }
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
# for reasons of its own, so a native failure proves nothing:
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
    "$BIN/cc65" --native816 -I "$R/include/native816" $(opts "$1") -o "$W/$1.s" "$M/$1.c" >"$W/$1.log" 2>&1 &&
    "$BIN/ca65" -o "$W/$1.o" "$W/$1.s" >>"$W/$1.log" 2>&1 &&
    "$BIN/ld65" -C "$R/lib/native816.cfg" -o "$W/$1.bin" "$W/$1.o" "$R/lib/native816.lib" >>"$W/$1.log" 2>&1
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
    if [ "$rc" -eq 254 ]; then pass=$((pass + 1)); else no "$n: exit $rc, expected run816's timeout (254)"; fi
done
# messages NAME REF [OPTION...]: cc65's messages for NAME equal to REF
messages() {
    n=$1
    ref=$2
    shift 2
    # from test/misc, as upstream runs it: the messages name the file as given
    (cd "$M" && "$BIN/cc65" --native816 "$@" -o "$W/$n.s" "$n.c" >/dev/null 2>"$W/$n.msg") || true
    "$W/isequal" "$W/$n.msg" "$ref" >/dev/null 2>&1
}
for n in $MESSAGES; do
    case "$n" in
        bug2515)
            # upstream runs it in both modes, against a .ref each
            if messages "$n" "$M/bug2515.c99.ref" --standard c99 && messages "$n" "$M/bug2515.ref"; then
                pass=$((pass + 1))
            else
                no "$n: cc65's messages differ from its .ref"
            fi ;;
        *)
            # shellcheck disable=SC2046 # the options are words
            if messages "$n" "$M/$n.ref" $(opts "$n"); then pass=$((pass + 1)); else no "$n: cc65's messages differ from $n.ref"; fi ;;
    esac
done
for n in $NOCOMPILE; do
    # shellcheck disable=SC2046 # the options are words
    if "$BIN/cc65" --native816 -I "$R/include/native816" $(opts "$n") -o "$W/$n.s" "$M/$n.c" >"$W/$n.nat" 2>&1; then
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
skipped=$(echo $GOTO | wc -w)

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
if messages goto "$W/bad.ref"; then no "a changed message line compared equal"; fi

rm -rf "$W"
echo "native 65816 test/misc: $pass passed, $fail failed, $skipped not run (listed)"
[ "$fail" -eq 0 ]

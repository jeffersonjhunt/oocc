#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc C6(b): cc65's test/corpus/val and test/corpus/ref as OODOS 2.x programs (plans/c6-oodos-programs.md, C6(b);
# oodos's hw/future/oocc-programs.md, part 5). Every program the large model's native suites run optimised
# (OOCC_MODEL=large OOCC_OPT=-O test/oocc/val.sh and ref.sh) is built by cl65 -t oodos -O and run under the pinned
# OODOS card on the emulated OO-2, by RUNNER.816 (runner.c) and PROC_RUN, as test/oodos/run.sh runs FIRST.816:
#
# - test/corpus/val's must end by exit with 0; test/corpus/ref's too, and say what the same program built by the
#   host's gcc with cc65's test/ref/Makefile's flags (ref.sh's GCCFLAGS) says (test/corpus/isequal.c compares them, as
#   ref.sh does). Each runs with stdin the console (no program reads it) and its folder the volume's root, which holds
#   test/corpus/ref's *.in.
# - The programs not run are the native suites' own (val.sh --skips, ref.sh --skips), each with its reason. The
#   large model's stale checks are made here too: each program that assumes the small model must still fail as
#   val.sh records (run816's cycle limit, exit 254, is a hang here).
#   OODOS's own lists (OODOS_SKIP, OODOS_HEAP, below; the owner's answers on C6(b)) come after them.
# - Each batch's volume, unmounted after its runs, must be clean to oofs's fsck.oofs.
# - OOCC_OODOS_SAMPLE=N runs every Nth of test/corpus/val's judged programs (ci/check.sh: 4 on x86-64).
# - The programs are split into batches, a volume and a boot each, run at once (OOCC_OODOS_JOBS, default the CPU
#   count, and one more for the guards). A run has 1,000,000,000 cycles (LIMIT, below, says why): past them it is
#   reported as a hang, and the harness (harness.cpp) boots again and goes on after it. A run that ends by a fault,
#   or doesn't start, is reported as such.
# - The checks must be able to fail: a program that hangs, then one that returns 3 and one that executes BRK, are a
#   batch of their own, and must be reported so (the last two after the boot again); and cf's run with its
#   output's last line altered must fail.
#
# Figures, records and not checks: each run's deepest stack use (the harness's), the largest named; the time the
# boots took; each program's code (its own and the library's) and data, from its .816's header.
#
# A program that needs a stack over the default 4,096 bytes is named in STACKS below, with what it's linked with.
#
# Usage: test/oodos/suites.sh BINDIR [OUTDIR]     OUTDIR keeps each run's output, the transcripts and the figures
set -e

# split_runs DIR TRANSCRIPT...: each run's output (between its run line and its exit line) in DIR/PATH (its "/" as "_"),
# and "PATH EXIT" a line in DIR/exits for each exit line. A program still open when its transcript ends, or when
# another's run line comes, has no exit line: nothing is credited to it from another file or another run.
split_runs() {
    d=$1
    shift
    : >"$d/exits"
    awk -v o="$d" '
        FNR == 1 && p != "" { close(f); p = "" }
        /^run: / {
            if (p != "") close(f)
            p = substr($0, 6); g = p; gsub("/", "_", g); f = o "/" g; printf "" > f
            next
        }
        p != "" && match($0, /exit: (code [0-9]+ how [0-9]+|error [0-9]+|[a-z ]+, after [0-9]+ cycles)$/) {
            printf "%s", substr($0, 1, RSTART - 1) > f
            close(f)
            print p " " substr($0, RSTART + 6) >> (o "/exits")
            p = ""
            next
        }
        p != "" { print > f }
    ' "$@"
}
# "suites.sh --split DIR TRANSCRIPT...": split_runs alone, to see what it credits to whom
if [ "$1" = "--split" ]; then
    shift
    split_runs "$@"
    cat "$1/exits"
    exit 0
fi

[ $# -ge 1 ] || { echo "usage: $0 BINDIR [OUTDIR]" >&2; exit 2; }
BIN=$(cd "$1" && pwd)
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../.." && pwd)
[ -f "$R/lib/oodos.lib" ] && [ -f "$R/lib/oodos.cfg" ] ||
    { echo "no lib/oodos.lib: build it with make lib" >&2; exit 2; }
OOFS=$(sh "$R/ci/fetch-pin.sh" oofs)
CARD=$(sh "$R/ci/fetch-card.sh")
KIT=$(sh "$R/ci/fetch-card.sh" --kit)
PIN=$(head -1 "$R/util/run816/ooe-6502.pin")
OOE=${OOCC_CACHE:-$HOME/.cache/oocc}/ooe-6502-$PIN
B816=$(mktemp -d "${TMPDIR:-/tmp}/oocc-suites-run816.XXXXXX")
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-suites.XXXXXX")
trap 'rm -rf "$W" "$B816"' EXIT
[ -f "$OOE/.oocc-built" ] || sh "$R/ci/run816.sh" "$B816" >/dev/null
OUT=${2:-$W/out}
mkdir -p "$OUT"
# (an OUTDIR used before: its transcripts, perhaps of more batches, would be read with this run's)
rm -rf "$OUT/val" "$OUT/ref" "$OUT"/com1-*.txt "$OUT"/stack-*.txt
mkdir -p "$OUT/val" "$OUT/ref"
HOSTCC=${HOSTCC:-gcc}
JOBS=${OOCC_OODOS_JOBS:-$(nproc 2>/dev/null || echo 4)}
# A run's cycles: run816's 400,000,000 for the native suites, and as much again and more for the console, which
# run816 doesn't charge: COM1 takes about 7,400 cycles a byte, and lib_common_strndup says 77 KB (570,000,000)
LIMIT=1000000000
# OOCC_OODOS_SAMPLE=N runs every Nth of test/corpus/val's programs to be judged, all of test/corpus/ref and the
# guards; the stale checks that run programs are left to the full run (ci/check.sh on arm64, or ci/oodos-suites.sh). ci/check.sh sets
# 4 on x86-64 (the owner's answer 3 on C6(b)). 1, the default: every one.
SAMPLE=${OOCC_OODOS_SAMPLE:-1}
case $SAMPLE in '' | *[!0-9]* | 0) echo "$0: OOCC_OODOS_SAMPLE is a number from 1, not '$SAMPLE'" >&2; exit 2 ;; esac
sampled=0
# Programs whose stack is over 4,096 bytes: "NAME:BYTES ..." (none)
STACKS=

# The harness, and oofs's tools, as run.sh builds them
cmake -S "$H" -B "$W/harness" -DCMAKE_BUILD_TYPE=Release -Dooe-6502_DIR="$OOE/build" >"$W/harness.log" 2>&1 &&
    cmake --build "$W/harness" >>"$W/harness.log" 2>&1 || { cat "$W/harness.log"; echo "FAIL: the harness"; exit 1; }
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -o "$W/mkfs.oofs" \
    "$OOFS/cmd/mkfs.c" "$OOFS"/lib/*.c "$OOFS"/host/*.c
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -I "$OOFS/cmd" -I "$OOFS/fuse" \
    -o "$W/oofs" "$OOFS/cmd/oofs.c" "$OOFS/cmd/vol.c" "$OOFS/cmd/osg.c" "$OOFS/cmd/bundle.c" "$OOFS/fuse/fmap.c" \
    "$OOFS"/lib/*.c "$OOFS"/host/*.c
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -o "$W/fsck.oofs" \
    "$OOFS/cmd/fsck.c" "$OOFS"/lib/*.c "$OOFS"/host/*.c
"$HOSTCC" -O2 -o "$W/isequal" "$R/test/corpus/isequal.c"

fail=0
bad() { echo "FAIL: $*"; fail=$((fail + 1)); }

# The lists: the native suites' own, the large model's, optimised
OOCC_MODEL=large OOCC_OPT=-O sh "$R/test/oocc/val.sh" --skips >"$W/val.skips"
sh "$R/test/oocc/ref.sh" --skips >"$W/ref.skips"
GCCFLAGS=$(sh "$R/test/oocc/ref.sh" --gccflags)
while read -r n kind why; do
    [ -f "$R/test/corpus/val/$n.c" ] || bad "$n is listed as not run, but isn't in test/corpus/val"
done <"$W/val.skips"
while read -r n kind why; do
    [ -f "$R/test/corpus/ref/$n.c" ] || bad "$n is listed as not run, but isn't in test/corpus/ref"
done <"$W/ref.skips"
# OODOS's own, the owner's answers on C6(b) (plans/c6-oodos-programs.md, 2026-12-06):
# - not run, and no stale check: pptest3 (one of the large model's, above, listed as failing with exit 254). It
#   passes a pointer for %d, which is undefined in C, and %s then reads a pointer out of line: whether it passes
#   depends on what a stray bank holds (an unmapped bank under run816; RAM on the OO-2, where it passes);
OODOS_SKIP="pptest3"
# - not run: bss-name-decl (one of the large model's, above, listed as failing with exit 1). It returns
#   (unsigned) &n >= 0x100, the address within the data bank, which under OODOS is where the loader put the data
#   segment in its bank: it passes or fails by the placement (plans/lean-start.md, the owner's answer 2 on the build);
OODOS_PLACED="bss-name-decl"
# - run, and each must fail as oodos_fails records, or the run fails (a stale entry): what the test assumes of a
#   heap that can't grow. OODOS's heap takes more memory from OODOS when it needs it, a block over 4 KB memory of
#   its own (doc/oodos.md), so the large allocation the test expects to fail succeeds.
OODOS_HEAP="lib_common_pmemalign lib_common_realloc lib_common_strdup lib_common_strndup"
# oodos_fails NAME: the exit code of one of OODOS_HEAP, a space, and a line of what it prints, as measured
oodos_fails() {
    case $1 in
        lib_common_pmemalign) echo "1 posix_memalign did not return ENOMEM when no memory is available" ;;
        lib_common_realloc) echo "1 realloc (buf, 58000) returned something" ;;
        lib_common_strdup) echo "1 strdup did not return NULL" ;;
        lib_common_strndup) echo "1 error is not ENOMEM" ;;
        *) echo "none" ;;
    esac
}
for n in $OODOS_SKIP $OODOS_PLACED $OODOS_HEAP; do
    [ -f "$R/test/corpus/val/$n.c" ] || bad "$n is listed as not run under OODOS, but isn't in test/corpus/val"
done
# Their kinds override the native lists': skip, or heap (checked as model is)
for n in $OODOS_SKIP; do
    sed -i "/^$n /d" "$W/val.skips"
    echo "$n skip OODOS: it passes a pointer for %d, undefined in C; the result depends on a stray bank" \
        >>"$W/val.skips"
done
for n in $OODOS_PLACED; do
    sed -i "/^$n /d" "$W/val.skips"
    echo "$n skip OODOS: (unsigned) &n is its address within the data bank, which OODOS's placement decides" \
        >>"$W/val.skips"
done
for n in $OODOS_HEAP; do
    sed -i "/^$n /d" "$W/val.skips"
    echo "$n heap OODOS: its heap meets the large allocation the test expects to fail; exits $(oodos_fails "$n")" \
        >>"$W/val.skips"
done
kind() { awk -v n="$1" '$1 == n { print $2 }' "$2"; }

# The programs, in V/ (test/corpus/val's), R/ (test/corpus/ref's) and G/ (the guards'); "SUITE NAME" a line in
# $W/programs
mkdir -p "$W/vol/V" "$W/vol/R" "$W/vol/G" "$W/gcc"
: >"$W/programs"
build() { # SUITE DIR NAME SOURCE: its .816, or a line in $W/notbuilt
    st=
    for s in $STACKS; do [ "${s%%:*}" = "$3" ] && st="--stack-size ${s#*:}"; done
    # shellcheck disable=SC2086 # st is words
    "$BIN/cl65" -t oodos -O $st -o "$W/vol/$2/$3.816" "$4" >"$W/$1.$3.log" 2>&1 ||
        { echo "$1 $3 $(grep -i -m1 'error' "$W/$1.$3.log")" >>"$W/notbuilt"; rm -f "$W/vol/$2/$3.816"; return 1; }
}
: >"$W/notbuilt"
vskipped=0
vexpected=0
for f in "$R"/test/corpus/val/*.c; do
    n=$(basename "$f" .c)
    k=$(kind "$n" "$W/val.skips")
    case "$k" in
        skip) vskipped=$((vskipped + 1)); continue ;;
        model | heap)
            # Run as expected failures; their stale checks are the full run's: a sample is the owner's "all of
            # test/corpus/ref, every fourth test/corpus/val program, and the guards", and they're among its not run
            [ "$SAMPLE" -eq 1 ] || { vskipped=$((vskipped + 1)); continue; }
            vexpected=$((vexpected + 1)) ;;
        *)
            # A sample (OOCC_OODOS_SAMPLE=N): every Nth of the programs judged, counted from the first
            nval=$((${nval:-0} + 1))
            [ $(((nval - 1) % SAMPLE)) -eq 0 ] || { sampled=$((sampled + 1)); continue; } ;;
    esac
    build val V "$n" "$f" && echo "val $n" >>"$W/programs"
done
rskipped=0
for f in "$R"/test/corpus/ref/*.c; do
    n=$(basename "$f" .c)
    [ -z "$(kind "$n" "$W/ref.skips")" ] || { rskipped=$((rskipped + 1)); continue; }
    build ref R "$n" "$f" && echo "ref $n" >>"$W/programs"
    # gcc's reference, run as ref.sh runs it: in a folder of its own with the *.in, stdin /dev/null
    mkdir -p "$W/gcc/$n"
    cp "$R"/test/corpus/ref/*.in "$W/gcc/$n/"
    # shellcheck disable=SC2086 # GCCFLAGS are words
    if ! "$HOSTCC" $GCCFLAGS -o "$W/gcc/$n.exe" "$f" >"$W/gcc/$n.log" 2>&1; then
        echo "ref $n gcc didn't build it: $(grep -m1 'error' "$W/gcc/$n.log")" >>"$W/notbuilt"
    elif ! (cd "$W/gcc/$n" && "../$n.exe" </dev/null >"../$n.ref" 2>/dev/null); then
        echo "ref $n gcc's reference exited nonzero, so its output can't be trusted" >>"$W/notbuilt"
    fi
done
while read -r s n why; do
    bad "$n ($s) didn't build: $why"
    sed -i "/^$s $n\$/d" "$W/programs"
done <"$W/notbuilt"
# The guards: exit 3, a hang and a fault, each must be reported so
printf 'int main(void) { return 3; }\n' >"$W/three.c"
printf 'int main(void) { for (;;) {} }\n' >"$W/hang.c"
printf 'int main(void) { __asm__("brk"); return 0; }\n' >"$W/fault.c"
for g in three hang fault; do
    "$BIN/cl65" -t oodos -O -o "$W/vol/G/$g.816" "$W/$g.c" || bad "the guard $g didn't build"
done

# The batches: the guards in one of their own, the hang first; the programs dealt out in turn to the others
"$BIN/cl65" -t oodos -O -o "$W/RUNNER.816" "$H/runner.c"
i=0
while [ "$i" -le "$JOBS" ]; do
    printf '# test/oodos/suites.sh: batch %s\n' "$i" >"$W/LIST$i.TXT"
    i=$((i + 1))
done
printf 'G/hang.816\nG/three.816\nG/fault.816\n' >>"$W/LIST$JOBS.TXT"
awk -v j="$JOBS" -v w="$W" '{ print ($1 == "val" ? "V" : "R") "/" $2 ".816" >> (w "/LIST" (NR - 1) % j ".TXT") }' \
    "$W/programs"

# A volume a batch: its list, the runner, its programs, test/corpus/ref's *.in
i=0
while [ "$i" -le "$JOBS" ]; do
    size=0
    for p in $(grep -v '^#' "$W/LIST$i.TXT"); do size=$((size + $(wc -c <"$W/vol/$p"))); done
    kb=$(( (size * 3 / 2) / 1024 + 512 ))
    img=$W/TESTS$i.IMG
    "$W/mkfs.oofs" -q -s "${kb}K" -b 1024 -n 2048 -L Tests -T 2026-12-04T12:00:00 "$img"
    "$W/oofs" "$img" cp "$W/RUNNER.816" :/RUNNER.816
    "$W/oofs" "$img" cp "$W/LIST$i.TXT" :/LIST.TXT
    for f in "$R"/test/corpus/ref/*.in; do "$W/oofs" "$img" cp "$f" ":/$(basename "$f")"; done
    for d in V R G; do
        grep -q "^$d/" "$W/LIST$i.TXT" && "$W/oofs" "$img" mkdir ":/$d"
    done
    for p in $(grep -v '^#' "$W/LIST$i.TXT"); do "$W/oofs" "$img" cp "$W/vol/$p" ":/$p"; done
    i=$((i + 1))
done

# The boots, at once
start=$(date +%s)
i=0
# (each bounded in the machine's time; and, should that fail, in an hour of the host's, if timeout is here). Its exit
# code 1 says a run hung or reached its stack's bottom, which the checks below find; any other goes in its stderr
TIMEOUT=
! command -v timeout >/dev/null 2>&1 || TIMEOUT="timeout 3600"
while [ "$i" -le "$JOBS" ]; do
    # shellcheck disable=SC2086 # TIMEOUT is words
    $TIMEOUT "$W/harness/oodosrun" -x "$LIMIT" -d "$W/vol" -v "$W/AFTER$i.IMG" "$OOE/$KIT" "$CARD" \
        "$W/TESTS$i.IMG" 4096 \
        >"$OUT/com1-$i.txt" 2>"$OUT/stack-$i.txt" ||
        { rc=$?; [ "$rc" -eq 1 ] || echo "its exit code: $rc" >>"$OUT/stack-$i.txt"; } &
    i=$((i + 1))
done
wait
took=$(($(date +%s) - start))

# Each run's output (between its run line and its exit line) and its exit line, by its path
mkdir -p "$W/runs"
split_runs "$W/runs" "$OUT"/com1-*.txt
exitof() { awk -v p="$1" '$1 == p { $1 = ""; sub(/^ /, ""); print; exit }' "$W/runs/exits"; }
# What the harness said that isn't a run's figure or a hang it went on after
went='^oodosrun: (a hang|the runner ended|it never started), after [0-9]+ cycles: .*; booting again$'
grep -h -v -E "^(stack|cycles): |$went" "$OUT"/stack-*.txt | sed 's/^/FAIL: the harness: /' >"$W/harness.said" || true
[ ! -s "$W/harness.said" ] || { head -20 "$W/harness.said"; fail=$((fail + 1)); }

# verdict SUITE PATH NAME: 0 if the run passed (it ended by exit with 0, and for test/corpus/ref said what gcc's did);
# otherwise 1, and why on stdout
verdict() {
    e=$(exitof "$2")
    o=$W/runs/$(echo "$2" | tr / _)
    if [ "$e" != "code 0 how 0" ]; then
        echo "$1 $3: ${e:-no exit line}, expected code 0 how 0: $(tail -c 160 "$o" 2>/dev/null | tr '\n' '|')"
        return 1
    fi
    if [ "$1" = ref ] && ! "$W/isequal" "$o" "$W/gcc/$3.ref" >/dev/null 2>&1; then
        echo "ref $3: output differs from gcc's: $(diff "$W/gcc/$3.ref" "$o" | head -3 | tr '\n' '|')"
        return 1
    fi
}

# The guards: each fails, and as it should
for g in "three:code 3 how 0" "hang:a hang, after " "fault:code 8 how 2"; do
    n=${g%%:*}
    e=$(exitof "G/$n.816")
    if verdict val "G/$n.816" "$n" >/dev/null; then
        bad "the guard $n passed: the check can't fail"
    fi
    case "$e" in "${g#*:}"*) ;; *) bad "the guard $n wasn't reported as \"${g#*:}\": ${e:-no exit line}" ;; esac
done

# The results
vpass=0 vfail=0 rpass=0 rfail=0
while read -r s n; do
    case $s in val) d=V ;; *) d=R ;; esac
    o=$W/runs/${d}_$n.816
    [ ! -f "$o" ] || cp "$o" "$OUT/$s/$n.out"
    k=
    [ "$s" != val ] || k=$(kind "$n" "$W/val.skips")
    if [ "$k" = model ] || [ "$k" = heap ]; then
        # The stale check: it must fail as val.sh records (model; run816's cycle limit, 254, as a hang), or as
        # oodos_fails does (heap)
        e=$(exitof "V/$n.816")
        if [ "$k" = model ]; then
            w=$(OOCC_MODEL=large OOCC_OPT=-O sh "$R/test/oocc/val.sh" --model-fails "$n")
        else
            w=$(oodos_fails "$n")
        fi
        code=${w%% *}
        text=${w#* }
        case "$code:$e" in
            254:"a hang, after "*) ok=yes ;;
            *:"code $code how 0") ok=yes ;;
            *) ok=no ;;
        esac
        if [ "$ok" = yes ] && [ -n "$text" ] && ! grep -qF "$text" "$o"; then ok=no; fi
        [ "$ok" = yes ] || bad "$n: listed ($k) as failing with exit $code${text:+ and \"$text\"}, but under OODOS: \
${e:-no exit line}"
        continue
    fi
    if why=$(verdict "$s" "$d/$n.816" "$n"); then
        if [ "$s" = val ]; then vpass=$((vpass + 1)); else rpass=$((rpass + 1)); fi
    else
        bad "$why"
        if [ "$s" = val ]; then vfail=$((vfail + 1)); else rfail=$((rfail + 1)); fi
    fi
done <"$W/programs"
# Each program, and each guard, has exactly one exit line
{ awk '{ print ($1 == "val" ? "V" : "R") "/" $2 ".816" }' "$W/programs"; printf 'G/%s.816\n' three hang fault; } |
    while read -r p; do
        c=$(awk -v p="$p" '$1 == p { c++ } END { print c + 0 }' "$W/runs/exits")
        [ "$c" -eq 1 ] || echo "FAIL: $p has $c exit lines, not 1"
    done >"$W/exitcount"
[ ! -s "$W/exitcount" ] || { head -20 "$W/exitcount"; fail=$((fail + $(wc -l <"$W/exitcount"))); }
[ "$vpass" -gt 0 ] && [ "$rpass" -gt 0 ] || bad "no test/corpus/val or no test/corpus/ref program passed"
# A changed line must be caught: cf's run again, by the same verdict, its output's last line altered
if [ -s "$W/runs/R_cf.816" ] && [ -s "$W/gcc/cf.ref" ] && [ "$(exitof R/cf.816)" = "code 0 how 0" ]; then
    sed '$ s/$/!/' "$W/runs/R_cf.816" >"$W/runs/R_cf-changed.816"
    echo "R/cf-changed.816 code 0 how 0" >>"$W/runs/exits"
    if verdict ref R/cf-changed.816 cf >/dev/null; then
        bad "an output with a line changed passed: the check can't fail"
    fi
else
    bad "cf's outputs are missing, so the must-fail check didn't run"
fi
# Each volume as its last boot left it, unmounted (harness.cpp's -v), must be clean to oofs's fsck (oodos's
# hw/future/oocc-programs.md, Tests: "fsck.oofs on the card's image after the file programs"). A batch booted again
# after a hang is checked only as its last boot left it: in a passing run only the guards' batch, which writes no
# file. An expected hang among the programs (a listed exit 254) would leave a volume unchecked: reconsider it then.
i=0
while [ "$i" -le "$JOBS" ]; do
    if [ ! -s "$W/AFTER$i.IMG" ]; then
        bad "batch $i's volume wasn't read back, so fsck.oofs didn't check it"
    elif ! "$W/fsck.oofs" -n "$W/AFTER$i.IMG" >"$W/fsck$i.txt" 2>&1; then
        bad "batch $i's volume isn't clean: $(tr '\n' '|' <"$W/fsck$i.txt" | cut -c1-300)"
    fi
    i=$((i + 1))
done
# A run whose stack reached its bottom
for l in "$OUT"/stack-*.txt; do
    c=$(grep -c 'reached its bottom' "$l" || true)
    [ "$c" -eq 0 ] || { grep 'reached its bottom' "$l" | sed 's/^/FAIL: /'; fail=$((fail + c)); }
done

# The figures, the guards left out: each run's deepest stack, and each program's code and data
grep -h '^stack: ' "$OUT"/stack-*.txt | grep -v ': G/' | awk '{ sub(/:$/, "", $5); print $2, $5, $6 }' | sort -n \
    >"$OUT/stacks.txt"
grep -h '^cycles: ' "$OUT"/stack-*.txt | grep -v ': G/' | awk '{ sub(/:$/, "", $2); print $2, $3 }' | sort -n \
    >"$OUT/cycles.txt"
awk '{ print ($1 == "val" ? "V" : "R") "/" $2 ".816" }' "$W/programs" | while read -r p; do
    # the segments' bytes in memory: the program's code, the library's (LIBCODE) and the data (oodos.cfg's order)
    for at in 36 52 68; do od -An -tu4 -j"$at" -N4 "$W/vol/$p"; done | tr '\n' ' '
    echo "$p"
done | awk '{ print $1, $2, $3, $4 }' >"$OUT/sizes.txt"
med() { sort -n | awk '{ a[NR] = $1 } END { print a[int((NR + 1) / 2)] }'; }
echo "stack: the deepest $(tail -1 "$OUT/stacks.txt" | awk '{ print $1 " bytes of " $2 ", " $3 }'); the median" \
    "$(med <"$OUT/stacks.txt") bytes, over $(wc -l <"$OUT/stacks.txt") runs"
echo "code: $(wc -l <"$OUT/sizes.txt") programs; their own: the median $(cut -d' ' -f1 "$OUT/sizes.txt" | med)," \
    "the largest $(sort -n "$OUT/sizes.txt" | tail -1 | awk '{ print $1 ", " $4 }'); the library's: the median" \
    "$(cut -d' ' -f2 "$OUT/sizes.txt" | med), the largest $(cut -d' ' -f2 "$OUT/sizes.txt" | sort -n | tail -1);" \
    "data in memory: the median $(cut -d' ' -f3 "$OUT/sizes.txt" | med) (bytes)"
echo "time: $(awk '{ s += $1 } END { printf "%.0f", s / 1e6 }' "$OUT/cycles.txt") million cycles in the runs, the" \
    "longest $(tail -1 "$OUT/cycles.txt" | awk '{ print $1 ", " $2 }'); $((JOBS + 1)) boots at once, $took s"
rm -rf "$W"
of=
if [ "$SAMPLE" -eq 1 ]; then
    of=", $vexpected run as expected failures"
else
    of=", $sampled not run (a sample: every ${SAMPLE}th)"
fi
echo "OODOS test/corpus/val programs: $vpass passed, $vfail failed, $vskipped not run (listed)$of"
echo "OODOS test/corpus/ref programs: $rpass passed, $rfail failed, $rskipped not run (listed)"
[ "$fail" -eq 0 ]

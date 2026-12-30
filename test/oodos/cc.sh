#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# cc65 as an OODOS 2.x program (oocc#2): CC65.816, built by src/oodos-tools.sh, compiles C files under the pinned
# OODOS card on the emulated OO-2, and each compile must be the host cc65's: its exit code, what it said and the
# assembly it wrote.
#
# - The files, each in one of three ways by its place in the list, in turn: `-t oodos -O` (LARGE, optimised),
#   `-t oodos` and `-O` (MEDIUM): "cd T:/" then "CC65.816 OPTIONS -I include -o out/FILE.s FILE.c", from a volume
#   holding the files under their paths in the tree, the headers in their folders (yacc.c's common.h), include/,
#   out/'s empty folders, CC65.816 and RUNNER.816.
# - The files are dealt out to batches, the longest first, a volume and a boot each, run at once (OOCC_OODOS_JOBS,
#   default the CPU count).
# - The same lists, their cd lines made the host's, run by runner.c's host build with the host's cc65 (argv[0] "",
#   as its wrapper gives it, so that it searches no folder of its own) on a copy of the same tree.
# - Every run's exit line and what it said (stdout and stderr together: OODOS has one console), and every file in
#   out/, by name and byte, must be the host's. Each volume must be clean to fsck.oofs afterwards, and no run may
#   hang or reach its stack's bottom.
#
# OOCC_OODOS_CC=subset, which ci/check.sh's oodos group runs, compiles test/oodos's C files (its programs and the
# runner), test/corpus/val/float-const-convert.c (floating constants converted, common/fp.c) and
# test/oocc/err/fpcast.c (a file the compiler refuses). test/oodos's C files include branches.c (oocc#181): a
# function of many branches, compiled at `-t oodos -O` whatever its place in the list (FIXED, below), which
# CC65.816 took past the limit below while PromoteSlots, an -O pass, searched the function for every branch's
# target from every insn. And long long (oocc#123, design revision 3's T2): test/oocc/c/llong.c, llongfold.c,
# llongmul.c and llrq.c, test/oocc/err/llerr.c and llwarn.c, and test/oocc/c/llconst.c and llswitch.c in both
# models (FIXED: -t oodos -O, LARGE, and -O, MEDIUM), the constants whose high words a CC65.816 that held them in
# its host's 32-bit long would lose. "all", the default, adds test/oocc/c/llongtable.c (every operator on every
# pair of types: about 27,000 million cycles at -t oodos -O, a third of the subset's, so it is left to "all", the
# owner's choice), test/corpus/ref, test/corpus/val, test/corpus/misc and test/oocc/err: every C file there.
#
# One run there is expected to differ, by a limit doc/oodos.md gives: test/oocc/err/bigfunc.c's body is one line of
# 139,267 bytes once its macros are expanded, more than a string can be in CC65.816 (32,768 bytes), so on the OO-2
# it must say "cc65: Out of memory - a string of more than 32768 bytes" and exit 1 where the host refuses its
# function. That run is checked against that, as strictly as any other against the host's, and named as expected.
#
# Figures, records and not checks: CC65.816's size (file, code, data), its cycles per run (the median and the
# largest), the deepest stack, the memory OODOS has free for its heap (MEM_INFO's, with CC65.816 loaded: the
# runner's "mem" line, oocc#123), and the time the boots took.
#
# Usage: test/oodos/cc.sh BINDIR [OUTDIR]     (BINDIR the host tools; OUTDIR keeps the transcripts and figures)
set -e
# No host time in what is made here (oocc#106): ca65, cc65, ar65 and (from oofs#8) oofs record SOURCE_DATE_EPOCH's
# time, 2026-12-04 12:00:00 UTC (the harness's clock), unless it is set already
export SOURCE_DATE_EPOCH="${SOURCE_DATE_EPOCH:-1796385600}"
[ $# -ge 1 ] || { echo "usage: $0 BINDIR [OUTDIR]" >&2; exit 2; }
BIN=$(cd "$1" && pwd)
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../.." && pwd)
[ -f "$R/lib/oodos.lib" ] && [ -f "$R/lib/oodos.cfg" ] ||
    { echo "no lib/oodos.lib: build it with make lib" >&2; exit 2; }
SUBSET=${OOCC_OODOS_CC:-all}
case $SUBSET in all | subset) ;; *) echo "$0: OOCC_OODOS_CC is all or subset, not '$SUBSET'" >&2; exit 2 ;; esac
OOFS=$(sh "$R/ci/fetch-pin.sh" oofs)
CARD=$(sh "$R/ci/fetch-card.sh")
KIT=$(sh "$R/ci/fetch-card.sh" --kit)
PIN=$(head -1 "$R/util/run816/ooe-6502.pin")
OOE=${OOCC_CACHE:-$HOME/.cache/oocc}/ooe-6502-$PIN
B816=$(mktemp -d "${TMPDIR:-/tmp}/oocc-cc-run816.XXXXXX")
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-cc.XXXXXX")
trap 'rm -rf "$W" "$B816"' EXIT
[ -f "$OOE/.oocc-built" ] || sh "$R/ci/run816.sh" "$B816" >/dev/null
OUT=${2:-$W/out}
rm -rf "$OUT"/com1-*.txt "$OUT"/stack-*.txt "$OUT/differ"
mkdir -p "$OUT"
HOSTCC=${HOSTCC:-gcc}
JOBS=${OOCC_OODOS_JOBS:-$(nproc 2>/dev/null || echo 4)}
# A run's cycles: a compile of 1,000 lines with -O takes a few thousand million, and the corpus's longest
# (compare-rev32.c with -O) about 27,500 million
LIMIT=40000000000

fail=0
bad() { echo "FAIL: $*"; fail=$((fail + 1)); }

# The harness, oofs's tools and the host runner, as asm.sh builds them
cmake -S "$H" -B "$W/harness" -DCMAKE_BUILD_TYPE=Release -Dooe-6502_DIR="$OOE/build" >"$W/harness.log" 2>&1 &&
    cmake --build "$W/harness" >>"$W/harness.log" 2>&1 || { cat "$W/harness.log"; echo "FAIL: the harness"; exit 1; }
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -o "$W/mkfs.oofs" \
    "$OOFS/cmd/mkfs.c" "$OOFS"/lib/*.c "$OOFS"/host/*.c
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -I "$OOFS/cmd" -I "$OOFS/fuse" \
    -o "$W/oofs" "$OOFS/cmd/oofs.c" "$OOFS/cmd/vol.c" "$OOFS/cmd/osg.c" "$OOFS/cmd/bundle.c" "$OOFS/fuse/fmap.c" \
    "$OOFS"/lib/*.c "$OOFS"/host/*.c
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -o "$W/fsck.oofs" \
    "$OOFS/cmd/fsck.c" "$OOFS"/lib/*.c "$OOFS"/host/*.c
"$HOSTCC" -O2 -D RUNNER_HOST -o "$W/runner" "$H/runner.c"
"$BIN/cl65" -t oodos -O -o "$W/RUNNER.816" "$H/runner.c"

# The program
sh "$R/src/oodos-tools.sh" "$W/tools" >"$W/tools.log" 2>&1 ||
    { cat "$W/tools.log"; echo "FAIL: src/oodos-tools.sh"; exit 1; }
# Its stack, from its .816 header (bytes 16 and 17: the OODOS 2.x Programmer's Guide, chapter 6)
STACK=$(od -An -tu2 -j16 -N2 "$W/tools/CC65.816" | tr -d ' ')

# The files, relative to the tree's top. FIXED's files are compiled with their own options, whatever their place,
# and left out of the list's turns, so that every other file keeps its options: branches.c at -O (oocc#181), which
# it is there to test, and llconst.c and llswitch.c in each model (oocc#123), a run each (a file's second run
# writes its .s as NAME-2.s)
FIXED="test/oodos/branches.c:-t oodos -O
test/oocc/c/llconst.c:-t oodos -O
test/oocc/c/llconst.c:-O
test/oocc/c/llswitch.c:-t oodos -O
test/oocc/c/llswitch.c:-O"
(
    cd "$R"
    ls test/oodos/*.c test/oocc/c/llong.c test/oocc/c/llongfold.c test/oocc/c/llongmul.c test/oocc/c/llrq.c | grep -v -x -F "$(echo "$FIXED" | cut -d: -f1)"
    echo test/corpus/val/float-const-convert.c
    echo test/oocc/err/fpcast.c
    echo test/oocc/err/llerr.c
    echo test/oocc/err/llwarn.c
    [ "$SUBSET" = subset ] || ls test/oocc/c/llongtable.c test/corpus/ref/*.c test/corpus/val/*.c test/corpus/misc/*.c \
        test/oocc/err/*.c
) | awk '!seen[$0]++' >"$W/files"
nfiles=$(wc -l <"$W/files")

# The runs: "N LINES FILE OPTIONS" a line, N counted from 1, and the options in turn
awk '{ o = (NR % 3 == 1) ? "-t oodos -O" : (NR % 3 == 2) ? "-t oodos" : "-O"; print NR, $0, o }' "$W/files" |
    while read -r n f o; do echo "$n $(wc -l <"$R/$f") $f $o"; done >"$W/runlist"
echo "$FIXED" | while IFS=: read -r f o; do
    nfiles=$((nfiles + 1))
    echo "$f" >>"$W/files"
    echo "$nfiles $(wc -l <"$R/$f") $f $o" >>"$W/runlist"
done
nfiles=$(wc -l <"$W/files")
sort -u "$W/files" >"$W/files.u"

# The lists: the runs dealt out to batches 0 to JOBS-1, the longest first, each to the batch with the least so far
# (a run's weight its file's lines and 300 more, for the program's load), each list in the runs' order
sort -k2,2nr -k1,1n "$W/runlist" |
    awk -v j="$JOBS" '{ b = 0; for (i = 1; i < j; i++) if (load[i] < load[b]) b = i; load[b] += $2 + 300; print $1, b }' |
    sort -k1,1n >"$W/batches"
i=0
while [ "$i" -lt "$JOBS" ]; do
    printf '# test/oodos/cc.sh: batch %s\ncd T:/\n' "$i" >"$W/LIST$i.TXT"
    i=$((i + 1))
done
# (batch 0's list starts with the runner's "mem" line: MEM_INFO's figures with CC65.816 loaded. awk's first print to
# a list truncates it, so the line is awk's own)
awk -v w="$W" '
    FNR == NR { batch[$1] = $2; next }
    batch[$1] == 0 && !mem { print "mem CC65.816" > (w "/LIST0.TXT"); mem = 1 }
    {
        line = "CC65.816"
        for (i = 4; i <= NF; i++) line = line " " $i
        s = $3; sub(/\.c$/, "", s)
        s = s ((++runs[$3] > 1) ? "-" runs[$3] : "") ".s"
        print line " -I include -o out/" s " " $3 > (w "/LIST" batch[$1] ".TXT")
    }' "$W/batches" "$W/runlist"

# The tree the compiler reads: the files, the headers in their folders (which they include as "common.h"), and
# include/, and out/'s empty folders
mkdir -p "$W/tree/out"
cp -r "$R/include" "$W/tree/include"
while read -r f; do
    mkdir -p "$W/tree/$(dirname "$f")" "$W/tree/out/$(dirname "$f")"
    cp "$R/$f" "$W/tree/$f"
done <"$W/files.u"
sed 's#/[^/]*$##' "$W/files.u" | sort -u | while read -r d; do
    for h in "$R/$d"/*.h; do
        [ ! -f "$h" ] || cp "$h" "$W/tree/$d/"
    done
done

# The host's copy, and its CC65.816: the host's cc65, with argv[0] "". runner.c gives the
# wrapper the T:/ path as argv[0]; the wrapper gives cc65 "" (exec -a "")
cp -r "$W/tree" "$W/host"
printf '#!/bin/bash\nexec -a "" "%s" "$@"\n' "$BIN/cc65" >"$W/host/CC65.816"
chmod +x "$W/host/CC65.816"

# The host's runs: every list, in turn, in the host's copy
i=0
: >"$W/host.txt"
while [ "$i" -lt "$JOBS" ]; do
    sed "s#^cd T:/#cd $W/host/#" "$W/LIST$i.TXT" >"$W/host/LIST$i.TXT"
    (cd "$W/host" && "$W/runner" "LIST$i.TXT" >>"$W/host.txt" 2>&1) || true
    i=$((i + 1))
done

# The volume: made once, and copied for each batch with its list. Its size is what it holds (oocc#212): the tree,
# CC65.816 and RUNNER.816, twice what the largest batch writes (its files in out/ as the host's runs wrote them, in
# 1,024-byte blocks), and 2,048 KB for OOFS's own; a guess of three times the tree outgrew the card's free space
big=0
i=0
while [ "$i" -lt "$JOBS" ]; do
    n=$(sed -n 's#.* -o \(out/[^ ]*\) .*#\1#p' "$W/LIST$i.TXT" | while read -r o; do
        [ ! -f "$W/host/$o" ] || wc -c <"$W/host/$o"
    done | awk '{ k += int(($1 + 1023) / 1024) } END { print k + 0 }')
    [ "$n" -le "$big" ] || big=$n
    i=$((i + 1))
done
kb=$(( $(du -sk "$W/tree" | cut -f1) + $(du -sk "$W/tools/CC65.816" | cut -f1) + $(du -sk "$W/RUNNER.816" | cut -f1) +
    big * 2 + 2048 ))
# The card's free space, which oodosrun adds the volume to as TESTS.IMG: its FAT16's free clusters, read from the
# card itself (its boot sector's figures, little-endian, and the first FAT's entries; 0 is free). A volume that
# doesn't fit stops the run here, as oodosrun would say only "the card is full" for every batch
u() { od -An -tu"$2" -j"$1" -N"$2" "$CARD" | tr -d ' '; } # OFFSET SIZE: a number of the boot sector's
bps=$(u 11 2) spc=$(u 13 1) rsvd=$(u 14 2) nfat=$(u 16 1) roots=$(u 17 2) fatsz=$(u 22 2) tot=$(u 19 2)
[ "$tot" -ne 0 ] || tot=$(u 32 4)
clusters=$(( (tot - rsvd - nfat * fatsz - (roots * 32 + bps - 1) / bps) / spc ))
free=$(od -An -v -tu2 -j$((rsvd * bps + 4)) -N$((clusters * 2)) "$CARD" |
    awk '{ for (i = 1; i <= NF; i++) if ($i == 0) n++ } END { print n + 0 }')
freekb=$(( free * spc * bps / 1024 ))
echo "volume: $kb KB a batch, of the card's $freekb KB free ($JOBS batches)"
if [ $(( (kb * 1024 + spc * bps - 1) / (spc * bps) )) -gt "$free" ]; then
    echo "FAIL: the volume, $kb KB, is more than the card's free space, $freekb KB: raise OOCC_OODOS_JOBS (now $JOBS)," \
        "so that each batch writes less"
    exit 1
fi
"$W/mkfs.oofs" -q -s "${kb}K" -b 1024 -n 4096 -L Tests -T 2026-12-04T12:00:00 "$W/BASE.IMG"
"$W/oofs" "$W/BASE.IMG" cp "$W/tools/CC65.816" :/CC65.816
"$W/oofs" "$W/BASE.IMG" cp "$W/RUNNER.816" :/RUNNER.816
(cd "$W/tree" && find . -mindepth 1 -type d | sort) |
    while read -r d; do "$W/oofs" "$W/BASE.IMG" mkdir ":/${d#./}"; done
(cd "$W/tree" && find . -type f | sort) |
    while read -r f; do "$W/oofs" "$W/BASE.IMG" cp "$W/tree/${f#./}" ":/${f#./}"; done
i=0
while [ "$i" -lt "$JOBS" ]; do
    cp "$W/BASE.IMG" "$W/TESTS$i.IMG"
    "$W/oofs" "$W/TESTS$i.IMG" cp "$W/LIST$i.TXT" :/LIST.TXT
    i=$((i + 1))
done


# The boots, at once (bounded as suites.sh's are)
start=$(date +%s)
TIMEOUT=
! command -v timeout >/dev/null 2>&1 || TIMEOUT="timeout 7200"
i=0
while [ "$i" -lt "$JOBS" ]; do
    # shellcheck disable=SC2086 # TIMEOUT is words
    $TIMEOUT "$W/harness/oodosrun" -x "$LIMIT" -v "$W/AFTER$i.IMG" "$OOE/$KIT" "$CARD" "$W/TESTS$i.IMG" \
        "$STACK" >"$OUT/com1-$i.txt" 2>"$OUT/stack-$i.txt" ||
        { rc=$?; [ "$rc" -eq 1 ] || echo "its exit code: $rc" >>"$OUT/stack-$i.txt"; } &
    i=$((i + 1))
done
wait
took=$(($(date +%s) - start))

# What the harness said that isn't a run's figure
grep -h -v -E "^(stack|cycles): " "$OUT"/stack-*.txt | sed 's/^/FAIL: the harness: /' >"$W/harness.said" || true
[ ! -s "$W/harness.said" ] || { head -20 "$W/harness.said"; fail=$((fail + 1)); }
grep -h 'reached its bottom' "$OUT"/stack-*.txt | sed 's/^/FAIL: /' >"$W/bottom" || true
[ ! -s "$W/bottom" ] || { cat "$W/bottom"; fail=$((fail + $(wc -l <"$W/bottom"))); }
grep -h '^runner: can' "$OUT"/com1-*.txt "$W/host.txt" | sed 's/^/FAIL: /' >"$W/nocd" || true
[ ! -s "$W/nocd" ] || { cat "$W/nocd"; fail=$((fail + $(wc -l <"$W/nocd"))); }

# Each run, by its run line (as asm.sh splits them): its exit line and what it said, the OO-2's against the host's,
# the runs put in their order by their output file
mkdir -p "$W/runs/oo2" "$W/runs/host"
split() { # SIDE TRANSCRIPT...
    o=$W/runs/$1
    shift
    awk -v o="$o" '
        /^run: / { n++; f = sprintf("%s/%05d", o, n); print substr($0, 6) > (o "/index"); printf "" > f; next }
        f != "" && match($0, /exit: (code [0-9]+ how [0-9]+|error [0-9]+|[a-z ]+, after [0-9]+ cycles)$/) {
            printf "%s", substr($0, 1, RSTART - 1) > f; close(f); f = ""
            print substr($0, RSTART) > (o "/exit")
            next
        }
        f != "" { print > f }
    ' "$@"
}
i=0
set --
while [ "$i" -lt "$JOBS" ]; do
    set -- "$@" "$OUT/com1-$i.txt"
    i=$((i + 1))
done
split oo2 "$@"
split host "$W/host.txt"
touch "$W/runs/oo2/index" "$W/runs/oo2/exit" "$W/runs/host/index" "$W/runs/host/exit"
# expected FILE EXIT SAID: the run of FILE, if there is one, must exit and say these on the OO-2, not the host's
expected() {
    k=$(awk -v f=" $1" 'substr($0, length($0) - length(f) + 1) == f { print NR; exit }' "$W/runs/host/index")
    [ -n "$k" ] || return 0
    printf '%s\n' "$3" >"$W/runs/host/$(printf '%05d' "$k")"
    awk -v k="$k" -v e="$2" 'NR == k { $0 = e } { print }' "$W/runs/host/exit" >"$W/exit.new"
    mv "$W/exit.new" "$W/runs/host/exit"
    echo "expected: $(sed -n "${k}p" "$W/runs/host/index"): the OO-2's string limit (doc/oodos.md)"
    nexpected=$((nexpected + 1))
}
nexpected=0
expected test/oocc/err/bigfunc.c "exit: code 1 how 0" "cc65: Out of memory - a string of more than 32768 bytes"
if ! cmp -s "$W/runs/oo2/index" "$W/runs/host/index"; then
    bad "the OO-2 ran other commands than the host: $(diff "$W/runs/host/index" "$W/runs/oo2/index" | head -3 | tr '\n' '|')"
fi
paste -d'\t' "$W/runs/host/index" "$W/runs/host/exit" "$W/runs/oo2/exit" | awk -F'\t' '$2 != $3' >"$W/exits"
[ ! -s "$W/exits" ] || { head -10 "$W/exits" | sed 's/^/FAIL: exit differs (host, OO-2): /'; fail=$((fail + 1)); }
k=1
while read -r line; do
    f=$(printf '%05d' "$k")
    cmp -s "$W/runs/oo2/$f" "$W/runs/host/$f" ||
        bad "what it said differs: $line: $(diff "$W/runs/host/$f" "$W/runs/oo2/$f" | head -4 | tr '\n' '|')"
    k=$((k + 1))
done <"$W/runs/host/index"
nruns=$((k - 1))
[ "$nruns" -eq "$nfiles" ] || bad "$nruns runs for $nfiles files"

# The files: out/ read back from each volume, merged, against the host's
mkdir -p "$W/back/out"
i=0
while [ "$i" -lt "$JOBS" ]; do
    if [ ! -s "$W/AFTER$i.IMG" ]; then
        bad "batch $i's volume wasn't read back"
    else
        "$W/fsck.oofs" -n "$W/AFTER$i.IMG" >"$W/fsck$i.txt" 2>&1 ||
            bad "batch $i's volume isn't clean: $(tr '\n' '|' <"$W/fsck$i.txt" | cut -c1-300)"
        "$W/oofs" "$W/AFTER$i.IMG" cp -r :/out "$W/back/$i"
        cp -r "$W/back/$i/." "$W/back/out/"
    fi
    i=$((i + 1))
done
(cd "$W/host/out" && find . -type f | sort) >"$W/files.host"
(cd "$W/back/out" && find . -type f | sort) >"$W/files.oo2"
cmp -s "$W/files.host" "$W/files.oo2" ||
    bad "the OO-2 made other files than the host: $(diff "$W/files.host" "$W/files.oo2" | head -4 | tr '\n' '|')"
nsame=0
while read -r f; do
    [ -f "$W/back/out/$f" ] || continue
    if cmp -s "$W/host/out/$f" "$W/back/out/$f"; then
        nsame=$((nsame + 1))
    else
        bad "out/${f#./} differs from the host's (both kept in OUTDIR/differ/)"
        for side in host back; do
            mkdir -p "$OUT/differ/$side/$(dirname "$f")"
            cp "$W/$side/out/$f" "$OUT/differ/$side/$f"
        done
    fi
done <"$W/files.host"
[ -s "$W/files.host" ] || bad "no file was compared"

# The figures
hex() { awk -v h="$1" 'BEGIN { n = 0; for (i = 1; i <= length(h); i++) n = n * 16 + index("0123456789ABCDEF", substr(h, i, 1)) - 1; print n }'; }
code=0 data=0 banks=0
for l in $(awk '/^Segment list:/ { s = 1; next } s && NF == 0 && n > 0 { exit }
                s && NF == 5 && $2 ~ /^[0-9A-F]+$/ { n++; print $1 ":" $4 }' "$W/tools/CC65.map"); do
    b=$(hex "${l#*:}")
    case ${l%%:*} in
        RODATA | DATA | BSS) data=$((data + b)) ;;
        STARTUP) code=$((code + b)) ;;
        *) code=$((code + b)) banks=$((banks + 1)) ;;
    esac
done
echo "CC65.816: $(wc -c <"$W/tools/CC65.816") bytes; code $code bytes in $banks banks (its own and the library's)," \
    "data $data (RODATA, DATA, BSS); stack $STACK"
grep -h '^cycles: ' "$OUT"/stack-*.txt >"$OUT/cycles.txt" || true
awk '{ sub(/:$/, "", $2); print $2 }' "$OUT/cycles.txt" | sort -n |
    awk '{ a[NR] = $1; s += $1 } END { if (NR) printf "CC65: %d runs, the median %.1f million cycles, the largest %.1f million, %.0f million in all\n", NR, a[int((NR + 1) / 2)] / 1e6, a[NR] / 1e6, s / 1e6 }'
grep -h '^stack: ' "$OUT"/stack-*.txt | awk '{ print $2 }' | sort -n | tail -1 | sed 's/^/stack: the deepest /; s/$/ bytes/'
# MEM_INFO's figures, the runner's "mem" lines in batch 0's transcript (a page 256 bytes)
grep -h '^mem: ' "$OUT/com1-0.txt" | head -2 | tr -d '\r' |
    awk '{ print } / loaded: / { sub(/,$/, "", $5); printf "heap: %d pages (%d bytes) free with CC65.816 loaded\n", $5, $5 * 256 }'
echo "time: $JOBS boots at once, $took s; $nruns runs, $nsame files the host's of $(wc -l <"$W/files.host")"
if [ "$fail" -eq 0 ]; then
    if [ "$nexpected" -eq 0 ]; then
        echo "cc65 on OODOS ($SUBSET): all passed"
    else
        echo "cc65 on OODOS ($SUBSET): all passed ($nexpected run as expected by a documented limit)"
    fi
else
    echo "cc65 on OODOS ($SUBSET): $fail failed"
    exit 1
fi

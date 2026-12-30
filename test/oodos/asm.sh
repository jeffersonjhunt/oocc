#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# ca65 and ld65 as OODOS 2.x programs (1.5 unit 9, oocc#22): CA65.816 and LD65.816, built by src/oodos-tools.sh, run
# test/asm's commands under the pinned OODOS card on the emulated OO-2, and each must do what the host's tools do.
#
# - The commands are test/asm's own: make -C test/asm, run on a copy of it with CA65 and LD65 as recorders, which note
#   each command line and its folder and run the host tool (so test/asm must pass on the host first).
# - Each ca65 command and the ld65 commands after it (which link what it made) are a unit; the units are dealt out
#   to batches, the longest first, a volume and a boot each, run at once (OOCC_OODOS_JOBS, default the CPU count).
#   A volume holds test/asm's sources (its references left out), testwrk/asm's empty folders, the two programs,
#   RUNNER.816 and the batch's LIST.TXT, in which "cd T:/test/asm/DIR" puts the runner in a unit's folder
#   (runner.c) and each command is "../../../CA65.816 ARGS" or LD65's, as make ran it from there.
# - The same lists, their cd lines made the host's, are run by runner.c's host build with the host's tools (given
#   --no-utf8 and --color off, as the OODOS programs start without UTF-8 or colour: oocc#36), in a copy of the same
#   tree whose files have the volume's modified times (ca65 writes its sources' times into its objects; OODOS's are
#   local, counted as UTC, so the copy's are those fields read as UTC).
# - Then every run's exit code and what it said (stdout and stderr together: OODOS has one console; OOCLib's
#   strerror text, "ENOENT (No such file or directory)", read as the host's, "No such file or directory"), and every
#   file in testwrk/ (objects, listings, images, by name and byte), must be the host's. An object may differ only in the
#   time it was assembled, which ca65 writes into it (sameobj.py). Each volume must be clean to fsck.oofs
#   afterwards, and no run may hang or reach its stack's bottom.
#
# OOCC_OODOS_ASM=subset runs only test/asm's cpudetect, err and scope-merge, opcodes's 65816 test, and every fourth
# listing test of at most 1,000 lines (in their names' order); ci/check.sh's oodos group runs that. "all", the
# default, runs all of test/asm.
#
# Figures, records and not checks: CA65.816's and LD65.816's sizes (file, code, data), each tool's cycles per run
# (the median and the largest), the deepest stack, and the time the boots took.
#
# Usage: test/oodos/asm.sh BINDIR [OUTDIR]     (BINDIR the host tools; OUTDIR keeps the transcripts and figures)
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
SUBSET=${OOCC_OODOS_ASM:-all}
case $SUBSET in all | subset) ;; *) echo "$0: OOCC_OODOS_ASM is all or subset, not '$SUBSET'" >&2; exit 2 ;; esac
OOFS=$(sh "$R/ci/fetch-pin.sh" oofs)
CARD=$(sh "$R/ci/fetch-card.sh")
KIT=$(sh "$R/ci/fetch-card.sh" --kit)
PIN=$(head -1 "$R/util/run816/ooe-6502.pin")
OOE=${OOCC_CACHE:-$HOME/.cache/oocc}/ooe-6502-$PIN
B816=$(mktemp -d "${TMPDIR:-/tmp}/oocc-asm-run816.XXXXXX")
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-asm.XXXXXX")
trap 'rm -rf "$W" "$B816"' EXIT
[ -f "$OOE/.oocc-built" ] || sh "$R/ci/run816.sh" "$B816" >/dev/null
OUT=${2:-$W/out}
rm -rf "$OUT"/com1-*.txt "$OUT"/stack-*.txt "$OUT/differ"
mkdir -p "$OUT"
HOSTCC=${HOSTCC:-gcc}
JOBS=${OOCC_OODOS_JOBS:-$(nproc 2>/dev/null || echo 4)}
# A run's cycles: the slowest of test/asm's (ca65 with a listing of a 6,076-line source) takes about 2,800 million
LIMIT=6000000000
# The tools' stack (oodos.cfg's default, which they link with)
STACK=4096

fail=0
bad() { echo "FAIL: $*"; fail=$((fail + 1)); }

# The harness, oofs's tools and the host runner, as run.sh builds them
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

# The programs
sh "$R/src/oodos-tools.sh" "$W/tools" >"$W/tools.log" 2>&1 ||
    { cat "$W/tools.log"; echo "FAIL: src/oodos-tools.sh"; exit 1; }

# The record: test/asm made on a copy, each tool's command line and folder (relative to the copy's top) noted
mkdir -p "$W/rec/test/corpus" "$W/rec/bin"
cp -r "$R/test/asm" "$W/rec/test/asm"
cp "$R/test/corpus/isequal.c" "$W/rec/test/corpus/"
for t in ca65 ld65; do
    cat >"$W/rec/bin/$t" <<EOF
#!/bin/sh
d=\$(pwd)
printf '%s %s' "\${d#$W/rec/}" $t >>"$W/rec/commands"
for a in "\$@"; do printf ' %s' "\$a" >>"$W/rec/commands"; done
echo >>"$W/rec/commands"
exec "$BIN/$t" "\$@"
EOF
    chmod +x "$W/rec/bin/$t"
done
: >"$W/rec/commands"
make -C "$W/rec/test/asm" QUIET=1 CA65="$W/rec/bin/ca65" LD65="$W/rec/bin/ld65" >"$W/rec.log" 2>&1 ||
    { tail -20 "$W/rec.log"; echo "FAIL: test/asm on the host, so its commands can't be compared"; exit 1; }

# The units: "UNIT FOLDER TOOL ARGS" a line, UNIT counted from 1 at each ca65 command; and "UNIT LINES" a line in
# $W/lines, its source's lines (the last of the ca65 command's arguments, as test/asm's Makefiles give it)
awk '$2 == "ca65" { u++ } { print u, $0 }' "$W/rec/commands" >"$W/units.all"
awk '$3 == "ca65" { print $1, $2 "/" $NF }' "$W/units.all" | while read -r u f; do
    echo "$u $(wc -l <"$W/rec/$f")"
done >"$W/lines"
# The subset keeps every unit outside listing/ and opcodes/, opcodes's 65816 test, and every fourth of the listing
# tests of at most 1,000 lines (both their runs): listing's 100 to 107, 6,076 lines each, take a third of the whole's
# cycles, ca65 up to 3,500 million a run.
if [ "$SUBSET" = subset ]; then
    awk '
        FNR == NR { lines[$1] = $2; next }
        $2 == "test/asm/listing" && $3 == "ca65" {
            n = $NF; sub(/\.s$/, "", n)
            if (lines[$1] > 1000) keep = 0
            else { if (!(n in seen)) seen[n] = k++; keep = seen[n] % 4 == 0 }
        }
        $2 == "test/asm/opcodes" && $3 == "ca65" { keep = $NF == "65816-opcodes.s" }
        $2 != "test/asm/listing" && $2 != "test/asm/opcodes" { keep = 1 }
        keep' "$W/lines" "$W/units.all" >"$W/units"
else
    cp "$W/units.all" "$W/units"
fi
nunits=$(awk '{ print $1 }' "$W/units" | sort -u | wc -l)
[ "$nunits" -gt 0 ] || { echo "FAIL: no commands recorded from test/asm"; exit 1; }

# The lists: the units dealt out to batches 0 to JOBS-1, the longest first, each to the batch with the least so far
# (a unit's weight its source's lines and 1,000 more, for the programs' load). For the volume, "cd T:/FOLDER" and
# "../../../TOOL.816 ARGS"; for the host, the same with the host tree's folder.
i=0
while [ "$i" -lt "$JOBS" ]; do
    printf '# test/oodos/asm.sh: batch %s\n' "$i" >"$W/LIST$i.TXT"
    i=$((i + 1))
done
awk '{ print $1 }' "$W/units" | sort -un | awk 'FNR == NR { w[$1] = $2; next } { print $1, w[$1] + 1000 }' \
    "$W/lines" - | sort -k2,2nr -k1,1n |
    awk -v j="$JOBS" '{ b = 0; for (i = 1; i < j; i++) if (load[i] < load[b]) b = i; load[b] += $2; print $1, b }' \
    >"$W/batches"
awk -v w="$W" '
    FNR == NR { batch[$1] = $2; next }
    $1 != u { u = $1; d = "" }
    {
        f = w "/LIST" batch[$1] ".TXT"
        if ($2 != d) { print "cd T:/" $2 > f; d = $2 }
        line = "../../../" toupper($3) ".816"
        for (i = 4; i <= NF; i++) line = line " " $i
        print line > f
    }' "$W/batches" "$W/units"

# The tree the tools read: test/asm without its references, Makefiles and sourcedate.sh, and testwrk/'s folders
mkdir -p "$W/tree/test"
(cd "$R/test" && find asm -type f ! -path 'asm/listing/ref/*' ! -name '*.ref' ! -name Makefile ! -name '*.txt' \
    ! -name sourcedate.sh) |
    while read -r f; do mkdir -p "$W/tree/test/$(dirname "$f")"; cp "$R/test/$f" "$W/tree/test/$f"; done
(cd "$W/rec" && find testwrk -type d) | while read -r d; do mkdir -p "$W/tree/$d"; done

# The volume: made once, and copied for each batch with its list, so every batch's files have the same times
kb=$(( $(du -sk "$W/tree" | cut -f1) * 3 + $(du -sk "$W/tools" | cut -f1) * 2 + 2048 ))
"$W/mkfs.oofs" -q -s "${kb}K" -b 1024 -n 2048 -L Tests -T 2026-12-04T12:00:00 "$W/BASE.IMG"
"$W/oofs" "$W/BASE.IMG" cp "$W/tools/CA65.816" :/CA65.816
"$W/oofs" "$W/BASE.IMG" cp "$W/tools/LD65.816" :/LD65.816
"$W/oofs" "$W/BASE.IMG" cp "$W/RUNNER.816" :/RUNNER.816
(cd "$W/tree" && find . -mindepth 1 -type d | sort) |
    while read -r d; do "$W/oofs" "$W/BASE.IMG" mkdir ":/${d#./}"; done
(cd "$W/tree" && find . -type f | sort) |
    while read -r f; do "$W/oofs" "$W/BASE.IMG" cp "$W/tree/${f#./}" ":/${f#./}"; done
# The host's copy, each file given the volume's time (OODOS's local time, which its stat counts as UTC)
cp -r "$W/tree" "$W/host"
(cd "$W/tree" && find . -mindepth 1 -type d | sort) | while read -r d; do
    "$W/oofs" "$W/BASE.IMG" ls -l ":/${d#./}" | awk '$NF !~ /\/$/ { print $5 "T" $6, $NF }' |
        while read -r t n; do TZ=UTC touch -d "$t" "$W/host/${d#./}/$n"; done
done
# The host's tools run as the OODOS programs do, with UTF-8 and colour off (oocc#36: OODOS's start as --no-utf8 and
# --color off leave them), and with argv[0] "", as their wrappers give it: given its path, a host tool would search the
# tree's asminc/, cfg/ and lib/ beside its bin/. The OODOS tools find their folders from argv[0] too (oocc#158), from
# OODOS 2.14 on, where argv[0] is their path: the volume's root, where they are, has nothing of those names in any
# case, so neither side finds anything by its own folder, whatever OODOS the card is.
for d in asminc cfg lib; do
    ! ls "$W/tree" | grep -qix "$d" ||
        { echo "FAIL: the volume's root has $d, which CA65.816 or LD65.816 would search"; exit 1; }
done
for t in ca65 ld65; do
    printf '#!/bin/bash\nexec -a "" "%s" --no-utf8 --color off "$@"\n' "$BIN/$t" \
        >"$W/host/$(echo "$t" | tr a-z A-Z).816"
    chmod +x "$W/host/$(echo "$t" | tr a-z A-Z).816"
done
i=0
while [ "$i" -lt "$JOBS" ]; do
    cp "$W/BASE.IMG" "$W/TESTS$i.IMG"
    "$W/oofs" "$W/TESTS$i.IMG" cp "$W/LIST$i.TXT" :/LIST.TXT
    i=$((i + 1))
done

# The host's runs: every list, in turn, in the host's copy
i=0
: >"$W/host.txt"
while [ "$i" -lt "$JOBS" ]; do
    sed "s#^cd T:/#cd $W/host/#" "$W/LIST$i.TXT" >"$W/host/LIST$i.TXT"
    (cd "$W/host" && "$W/runner" "LIST$i.TXT" >>"$W/host.txt" 2>&1) || true
    i=$((i + 1))
done

# The boots, at once (bounded as suites.sh's are)
start=$(date +%s)
TIMEOUT=
! command -v timeout >/dev/null 2>&1 || TIMEOUT="timeout 3600"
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

# Each run, by its run line in order (the OO-2's transcripts in batch order, as the host ran the lists): its exit line
# and what it said (as suites.sh splits them: an exit line may end a line the program left open), the OO-2's against
# the host's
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
# (the OO-2's text as the host's would be: strerror's "ENOENT (No such file or directory)" as the host's C
# library says it, "No such file or directory")
while [ "$i" -lt "$JOBS" ]; do
    sed -E 's/\<E[A-Z0-9]+ \(([^)]*)\)/\1/g' "$OUT/com1-$i.txt" >"$W/com1-$i.txt"
    set -- "$@" "$W/com1-$i.txt"
    i=$((i + 1))
done
split oo2 "$@"
split host "$W/host.txt"
touch "$W/runs/oo2/index" "$W/runs/oo2/exit" "$W/runs/host/index" "$W/runs/host/exit"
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

# The files: testwrk/ read back from each volume, merged, against the host's
mkdir -p "$W/back/testwrk"
i=0
while [ "$i" -lt "$JOBS" ]; do
    if [ ! -s "$W/AFTER$i.IMG" ]; then
        bad "batch $i's volume wasn't read back"
    else
        "$W/fsck.oofs" -n "$W/AFTER$i.IMG" >"$W/fsck$i.txt" 2>&1 ||
            bad "batch $i's volume isn't clean: $(tr '\n' '|' <"$W/fsck$i.txt" | cut -c1-300)"
        "$W/oofs" "$W/AFTER$i.IMG" cp -r :/testwrk "$W/back/$i"
        cp -r "$W/back/$i/." "$W/back/testwrk/"
    fi
    i=$((i + 1))
done
(cd "$W/host/testwrk" && find . -type f | sort) >"$W/files.host"
(cd "$W/back/testwrk" && find . -type f | sort) >"$W/files.oo2"
cmp -s "$W/files.host" "$W/files.oo2" ||
    bad "the OO-2 made other files than the host: $(diff "$W/files.host" "$W/files.oo2" | head -4 | tr '\n' '|')"
nfiles=0
nobj=0
while read -r f; do
    [ -f "$W/back/testwrk/$f" ] || continue
    nfiles=$((nfiles + 1))
    cmp -s "$W/host/testwrk/$f" "$W/back/testwrk/$f" && continue
    # an object: the same but for its assembly time (sameobj.py)
    if why=$(python3 -I "$H/sameobj.py" "$W/host/testwrk/$f" "$W/back/testwrk/$f"); then
        nobj=$((nobj + 1))
    else
        bad "testwrk/${f#./} differs from the host's${why:+: $why} (both kept in OUTDIR/differ/)"
        for side in host back; do
            mkdir -p "$OUT/differ/$side/$(dirname "$f")"
            cp "$W/$side/testwrk/$f" "$OUT/differ/$side/$f"
        done
    fi
done <"$W/files.host"
[ "$nfiles" -gt 0 ] || bad "no file was compared"

# The figures
hex() { awk -v h="$1" 'BEGIN { n = 0; for (i = 1; i <= length(h); i++) n = n * 16 + index("0123456789ABCDEF", substr(h, i, 1)) - 1; print n }'; }
for t in CA65 LD65; do
    # the map's segment list: code (STARTUP, CODE*, LIBCODE*) and data (RODATA, DATA, BSS)
    code=0 data=0
    for l in $(awk '/^Segment list:/ { s = 1; next } s && NF == 0 && n > 0 { exit }
                    s && NF == 5 && $2 ~ /^[0-9A-F]+$/ { n++; print $1 ":" $4 }' "$W/tools/$t.map"); do
        b=$(hex "${l#*:}")
        case ${l%%:*} in RODATA | DATA | BSS) data=$((data + b)) ;; *) code=$((code + b)) ;; esac
    done
    echo "$t.816: $(wc -c <"$W/tools/$t.816") bytes; code $code bytes (its own and the library's), data $data" \
        "(RODATA, DATA, BSS)"
done
grep -h '^cycles: ' "$OUT"/stack-*.txt >"$OUT/cycles.txt" || true
for t in CA65 LD65; do
    grep "$t.816" "$OUT/cycles.txt" | awk '{ sub(/:$/, "", $2); print $2 }' | sort -n |
        awk -v t="$t" '{ a[NR] = $1; s += $1 } END { if (NR) printf "%s: %d runs, the median %.1f million cycles, the largest %.1f million, %.0f million in all\n", t, NR, a[int((NR + 1) / 2)] / 1e6, a[NR] / 1e6, s / 1e6 }'
done
grep -h '^stack: ' "$OUT"/stack-*.txt | awk '{ print $2 }' | sort -n | tail -1 | sed 's/^/stack: the deepest /; s/$/ bytes/'
echo "time: $JOBS boots at once, $took s; $nunits units, $nruns runs, $nfiles files compared ($nobj" \
    "objects the same but for their assembly time)"

if [ "$fail" -ne 0 ]; then
    echo "asm on OODOS ($SUBSET): $fail failed"
    exit 1
fi
echo "asm on OODOS ($SUBSET): all passed"

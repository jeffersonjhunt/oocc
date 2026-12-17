#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc on the OO-2 (oocc#2): a 1,000-line program compiled, assembled and linked on the emulated OO-2 by CC65.816,
# CA65.816 and LD65.816, under the pinned OODOS card, once, with the time, the heap and the stack of each step. A
# measurement, run by hand: not part of oocc's build or tests (test/oodos/cc.sh is the test).
#
# The program is test/corpus/ref/yacc.c (1,006 lines, with its common.h). On one volume, in turn, a boot each, each
# on the volume the one before left:
#
#   CC65.816 -t oodos -O -I include -o yacc.s yacc.c          (compiled, optimised: as cl65 -t oodos -O)
#   CA65.816 -t oodos -o yacc.o yacc.s                          (assembled)
#   LD65.816 -C lib/oodos.cfg -o YACC.816 yacc.o lib/oodos.lib  (linked, as cl65 -t oodos links)
#   CC65.816 -t oodos -I include -o yacc0.s yacc.c             (compiled without -O, for an edit-and-run cycle)
#
# and the same on the host with the host's tools, in a copy of the same files with the volume's times. yacc.s,
# yacc0.s and YACC.816 must be the host's byte for byte, and yacc.o the same but for the time it was assembled
# (test/oodos/sameobj.py).
#
# The three programs are src/oodos-tools.sh's, linked again with util/selfhost/heapmeter.c and libsrc/oodos/heap.c
# compiled to call it, so that each says at exit the most pages its heap held. Each run's cycles are from the
# runner's key to its exit line (test/oodos/harness.cpp): the program's load from the volume included. Seconds are
# those cycles at the OO-2's 10.23 MHz.
#
# Usage: util/selfhost/cc65-oo2.sh [OUTDIR]     (from the tree's top, after make bin lib; OUTDIR keeps the
#                                                 transcript and the files made, $TMPDIR's otherwise)
set -e
R=$(cd "$(dirname "$0")/../.." && pwd)
H=$R/test/oodos
S=$R/util/selfhost
BIN=$R/bin
[ -f "$R/lib/oodos.lib" ] && [ -f "$R/lib/oodos.cfg" ] ||
    { echo "no lib/oodos.lib: build it with make lib" >&2; exit 2; }
OOFS=$(sh "$R/ci/fetch-pin.sh" oofs)
CARD=$(sh "$R/ci/fetch-card.sh")
KIT=$(sh "$R/ci/fetch-card.sh" --kit)
PIN=$(head -1 "$R/util/run816/ooe-6502.pin")
OOE=${OOCC_CACHE:-$HOME/.cache/oocc}/ooe-6502-$PIN
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-cc65-oo2.XXXXXX")
trap 'rm -rf "$W"' EXIT
[ -f "$OOE/.oocc-built" ] || sh "$R/ci/run816.sh" "$W/run816" >/dev/null
OUT=${1:-$W/out}
mkdir -p "$OUT"
HOSTCC=${HOSTCC:-gcc}
LIMIT=60000000000

# The harness, oofs's tools, the runner
cmake -S "$H" -B "$W/harness" -DCMAKE_BUILD_TYPE=Release -Dooe-6502_DIR="$OOE/build" >"$W/harness.log" 2>&1 &&
    cmake --build "$W/harness" >>"$W/harness.log" 2>&1 || { cat "$W/harness.log"; exit 1; }
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -o "$W/mkfs.oofs" \
    "$OOFS/cmd/mkfs.c" "$OOFS"/lib/*.c "$OOFS"/host/*.c
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -I "$OOFS/cmd" -I "$OOFS/fuse" \
    -o "$W/oofs" "$OOFS/cmd/oofs.c" "$OOFS/cmd/vol.c" "$OOFS/cmd/osg.c" "$OOFS/cmd/bundle.c" "$OOFS/fuse/fmap.c" \
    "$OOFS"/lib/*.c "$OOFS"/host/*.c
"$HOSTCC" -O2 -D RUNNER_HOST -o "$W/runner" "$H/runner.c"
"$BIN/cl65" -t oodos -O -o "$W/RUNNER.816" "$H/runner.c"

# The programs, and each linked again with the heap meter
sh "$R/src/oodos-tools.sh" "$W/tools" >"$W/tools.log" 2>&1 || { cat "$W/tools.log"; exit 1; }
mkdir -p "$W/meter" "$W/vol/lib"
# (heap.c as libsrc/Makefile builds it, each program linked as src/oodos-tools.sh links it, with its stack). Only
# heap.c's calls are renamed: the meter's own call to oodos_callp, renamed too, would be a call to itself, with no
# end (oocc#45)
for c in "$R/libsrc/oodos/heap.c" "$S/heapmeter.c"; do
    o=$W/meter/$(basename "$c" .c)
    meter=
    [ "$c" = "$S/heapmeter.c" ] || meter="-D oodos_callp=meter_callp"
    # shellcheck disable=SC2086 # meter is words
    "$BIN/cc65" -O --code-name LIBCODE -I "$R/include" -I "$R/libsrc/sys" --model large -D __OOCC_LARGE__=1 \
        -D __OODOS__=1 $meter -o "$o.s" "$c"
    "$BIN/ca65" -o "$o.o" "$o.s"
done
for t in cc65 ca65 ld65; do
    up=$(echo "$t" | tr a-z A-Z)
    stack=$(od -An -tu2 -j16 -N2 "$W/tools/$up.816" | tr -d ' ')
    "$BIN/ld65" -C "$R/lib/oodos.cfg" -D __STACKSIZE__="$stack" -m "$W/$up.map" -o "$W/vol/$up.816" \
        "$R/wrk/oodos/$t"/*.o "$W/meter/heap.o" "$W/meter/heapmeter.o" "$R/lib/oodos.lib"
done

# The volume: the program, include/, the library and its config, the tools and the runner
cp "$R/test/corpus/ref/yacc.c" "$R/test/corpus/ref/common.h" "$W/vol/"
cp -r "$R/include" "$W/vol/include"
cp "$R/lib/oodos.lib" "$R/lib/oodos.cfg" "$W/vol/lib/"
kb=$(( $(du -sk "$W/vol" | cut -f1) * 3 + 4096 ))
"$W/mkfs.oofs" -q -s "${kb}K" -b 1024 -n 4096 -L Tests -T 2026-12-04T12:00:00 "$W/IMG0"
(cd "$W/vol" && find . -mindepth 1 -type d | sort) | while read -r d; do "$W/oofs" "$W/IMG0" mkdir ":/${d#./}"; done
(cd "$W/vol" && find . -type f | sort) | while read -r f; do "$W/oofs" "$W/IMG0" cp "$W/vol/${f#./}" ":/${f#./}"; done
"$W/oofs" "$W/IMG0" cp "$W/RUNNER.816" :/RUNNER.816

# The host's copy, and its tools: the host's, with argv[0] "" as runner.c gives it
mkdir -p "$W/host/lib"
cp "$W/vol/yacc.c" "$W/vol/common.h" "$W/host/"
cp -r "$W/vol/include" "$W/host/include"
cp "$W/vol/lib/oodos.lib" "$W/vol/lib/oodos.cfg" "$W/host/lib/"
printf '#!/bin/bash\nexec -a "" "%s" "$@"\n' "$BIN/cc65" >"$W/host/CC65.816"
for t in ca65 ld65; do
    printf '#!/bin/bash\nexec -a "" "%s" --no-utf8 --color off "$@"\n' "$BIN/$t" \
        >"$W/host/$(echo "$t" | tr a-z A-Z).816"
done
chmod +x "$W/host"/*.816
# voltimes IMAGE: the host's files given the volume's times (OODOS's local time, which its stat counts as UTC):
# ca65 writes its sources' times into its object
voltimes() {
    "$W/oofs" "$1" ls -l ":/" | awk '$NF !~ /\/$/ { print $5 "T" $6, $NF }' |
        while read -r t n; do [ ! -f "$W/host/$n" ] || TZ=UTC touch -d "$t" "$W/host/$n"; done
}
voltimes "$W/IMG0"

# The steps, a boot each, each on the volume the one before left, with its program's stack (from its header)
cat >"$W/steps" <<'EOF2'
CC65.816 -t oodos -O -I include -o yacc.s yacc.c
CA65.816 -t oodos -o yacc.o yacc.s
LD65.816 -C lib/oodos.cfg -o YACC.816 yacc.o lib/oodos.lib
CC65.816 -t oodos -I include -o yacc0.s yacc.c
EOF2
: >"$OUT/com1.txt"
: >"$OUT/harness.txt"
: >"$OUT/host.txt"
start=$(date +%s)
n=0
while read -r line; do
    n=$((n + 1))
    printf 'cd T:/\n%s\n' "$line" >"$W/LIST.TXT"
    cp "$W/IMG$((n - 1))" "$W/IN.IMG"
    "$W/oofs" "$W/IN.IMG" rm :/LIST.TXT 2>/dev/null || true
    "$W/oofs" "$W/IN.IMG" cp "$W/LIST.TXT" :/LIST.TXT
    stack=$(od -An -tu2 -j16 -N2 "$W/vol/${line%% *}" | tr -d ' ')
    "$W/harness/oodosrun" -x "$LIMIT" -v "$W/IMG$n" "$OOE/$KIT" "$CARD" "$W/IN.IMG" "$stack" \
        >>"$OUT/com1.txt" 2>>"$OUT/harness.txt" </dev/null || echo "the harness: exit $? ($line)" >>"$OUT/harness.txt"
    sed "s#^cd T:/#cd $W/host/#" "$W/LIST.TXT" >"$W/host/LIST.TXT"
    (cd "$W/host" && "$W/runner" LIST.TXT >>"$OUT/host.txt" 2>&1) || true
    voltimes "$W/IMG$n"
done <"$W/steps"
took=$(($(date +%s) - start))
mkdir -p "$OUT/oo2" "$OUT/host-files"
for f in yacc.s yacc.o YACC.816 yacc0.s; do
    "$W/oofs" "$W/IMG$n" cp ":/$f" "$OUT/oo2/$f" 2>/dev/null || echo "no $f on the volume"
    [ ! -f "$W/host/$f" ] || cp "$W/host/$f" "$OUT/host-files/$f"
done

# The comparison: the files, and what each step said and its exit line
for f in yacc.s yacc0.s YACC.816; do
    if cmp -s "$OUT/oo2/$f" "$OUT/host-files/$f"; then echo "$f: the host's"; else echo "$f: DIFFERS from the host's"; fi
done
if cmp -s "$OUT/oo2/yacc.o" "$OUT/host-files/yacc.o" ||
    python3 -I "$H/sameobj.py" "$OUT/host-files/yacc.o" "$OUT/oo2/yacc.o"; then
    echo "yacc.o: the host's, but for its assembly time"
else
    echo "yacc.o: DIFFERS from the host's"
fi
grep -v '^heap: ' "$OUT/com1.txt" | sed 's/after [0-9]* cycles$/after N cycles/' >"$W/oo2.said"
sed "s#$W/host/#T:/#; s/after [0-9]* cycles$/after N cycles/" "$OUT/host.txt" >"$W/host.said"
if diff "$W/host.said" "$W/oo2.said" >"$W/said.diff"; then
    echo "what the steps said, and their exit lines: the host's"
else
    echo "what the steps said differs from the host's:"; head -20 "$W/said.diff"
fi
grep -v '^\(cycles\|stack\): ' "$OUT/harness.txt" || true

# The figures: each step's cycles and seconds, its deepest stack, its heap
echo "steps (cycles from the key to the exit line, the load included; seconds at 10.23 MHz):"
awk '
    FILENAME ~ /harness/ && /^cycles: / { c = $2; sub(/:$/, "", c); n++; cyc[n] = c; sub(/^cycles: [0-9]+: /, ""); line[n] = $0 }
    FILENAME ~ /harness/ && /^stack: / { s++; m = $5; sub(/:$/, "", m); st[s] = $2 " of " m }
    FILENAME ~ /com1/ && /^heap: / { h++; hp[h] = $4 " pages (" substr($6, 2) " bytes) in " $10 " allocations" }
    END {
        for (i = 1; i <= n; i++) {
            printf "  %s\n    %.0f million cycles, %.1f s; stack %s bytes; heap %s\n", line[i], cyc[i] / 1e6,
                cyc[i] / 10.23e6, st[i], hp[i]
            if (i <= 3) t += cyc[i]
        }
        if (n >= 3) printf "  compiled (-O), assembled and linked: %.0f million cycles, %.1f s\n", t / 1e6, t / 10.23e6
    }' "$OUT/harness.txt" "$OUT/com1.txt"
for t in CC65 CA65 LD65; do
    echo "$t.816: $(wc -c <"$W/vol/$t.816") bytes, stack $(od -An -tu2 -j16 -N2 "$W/vol/$t.816" | tr -d ' ')"
done
echo "the boots and runs took $took s on this machine"

#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc issue 140: <ooap.h> (libsrc/oodos/ooap.c, ooapop.s), the OO-AP from C, under OODOS 2.x on the emulated OO-2,
# on the card ooap-card.pin names with its kit (ci/fetch-card.sh --pin ooap-card.pin), an OODOS 2.18 with group $15's
# interface 2 (oocc#294), which card.pin's doesn't have yet. First ooap at util/run816/ooap.pin (ci/fetch-pin.sh) and
# the headers vendored from it, include/ooap/, are held to the pin by ooap's own tools/check_pin.py. Then APVEC.816
# (apvec.c), on a volume made as run.sh makes its own:
#
#   - with the card fitted (oodosrun -a): ooap's test vectors at the pin for the scalar operations in C's mode
#     (nearest-even, SINGLE), run through the library, bit for bit: the sets basic, edge and card, every file of the
#     mode but the arithmetic's in MBF40, which no 4-byte value holds (the FLD files convert every format to every
#     other, MBF40 and MBF64 among them). Every record must be right; how many there were is said.
#   - with the card fitted and held: APVEC.816 holds it and runs itself as a child that needs it, which must say
#     "OO-AP in use" and end with 1, and the holder's close must then work.
#   - with the card not fitted (no -a, module 5 empty): a program that needs it says "OO-AP required" and ends with 1.
#
# And (oocc#294) ooap_h_direct_wrappers: APDIR.816 (apdir.c, with apdir.s, the guide's copyable assembly), with the
# card fitted, drives the wrappers of OODOS 2.18's group $15 interface 2: the direct path's questions, whose answers
# must be right (a register written in the wrong order or width leaves them wrong), a second thread's question
# while the main thread holds the card's lock by hand (a wrapper that doesn't take the lock lets it come between),
# and the ring's calls once each. Every check must say ok, and the program end with 0.
#
# And a measurement, reported and never checked: the cycles of an add, a multiply and a divide through the library,
# each the harness's cycles for 1,000 of them less those for 1,000 turns of the same loop with none, and the
# library's size (ooap.o's and ooapop.o's segments).
#
# Usage: test/oodos/ooap.sh BINDIR [OUTDIR]     OUTDIR keeps COM1's text and the harness's stderr
set -e
# No host time in what is made here (oocc#106): SOURCE_DATE_EPOCH's time, 2026-12-04 12:00:00 UTC (the harness's
# clock), unless it is set already
export SOURCE_DATE_EPOCH="${SOURCE_DATE_EPOCH:-1796385600}"
[ $# -ge 1 ] || { echo "usage: $0 BINDIR [OUTDIR]" >&2; exit 2; }
BIN=$(cd "$1" && pwd)
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../.." && pwd)
[ -f "$R/lib/oodos.lib" ] && [ -f "$R/lib/oodos.cfg" ] ||
    { echo "no lib/oodos.lib: build it with make lib" >&2; exit 2; }
OOAP=$(sh "$R/ci/fetch-pin.sh" ooap)
python3 -I "$OOAP/tools/check_pin.py" "$R/util/run816/ooap.pin" "$OOAP" "$R/include/ooap" ||
    { echo "FAIL: util/run816/ooap.pin or include/ooap/ doesn't hold"; exit 1; }
OOFS=$(sh "$R/ci/fetch-pin.sh" oofs)
CARD=$(sh "$R/ci/fetch-card.sh" --pin ooap-card.pin)
KIT=$(sh "$R/ci/fetch-card.sh" --pin ooap-card.pin --kit)
PIN=$(head -1 "$R/util/run816/ooe-6502.pin")
OOE=${OOCC_CACHE:-$HOME/.cache/oocc}/ooe-6502-$PIN
B816=$(mktemp -d "${TMPDIR:-/tmp}/oocc-ooap-run816.XXXXXX")
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-ooap.XXXXXX")
trap 'rm -rf "$W" "$B816"' EXIT
[ -f "$OOE/.oocc-built" ] || sh "$R/ci/run816.sh" "$B816" >/dev/null
OUT=${2:-$W/out}
mkdir -p "$OUT"
HOSTCC=${HOSTCC:-gcc}

# The harness, and oofs's tools (as run.sh builds them)
cmake -S "$H" -B "$W/harness" -DCMAKE_BUILD_TYPE=Release -Dooe-6502_DIR="$OOE/build" >"$W/harness.log" 2>&1 &&
    cmake --build "$W/harness" >>"$W/harness.log" 2>&1 || { cat "$W/harness.log"; echo "FAIL: the harness"; exit 1; }
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -o "$W/mkfs.oofs" \
    "$OOFS/cmd/mkfs.c" "$OOFS"/lib/*.c "$OOFS"/host/*.c
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -I "$OOFS/cmd" -I "$OOFS/fuse" \
    -o "$W/oofs" "$OOFS/cmd/oofs.c" "$OOFS/cmd/vol.c" "$OOFS/cmd/osg.c" "$OOFS/cmd/bundle.c" "$OOFS/fuse/fmap.c" \
    "$OOFS"/lib/*.c "$OOFS"/host/*.c

"$BIN/cl65" -t oodos -O -o "$W/RUNNER.816" "$H/runner.c"
"$BIN/cl65" -t oodos -O -o "$W/APVEC.816" "$H/apvec.c"
"$BIN/cl65" -t oodos -O --asm-include-dir "$R/include" -o "$W/APDIR.816" "$H/apdir.c" "$H/apdir.s"
STACK=$(od -An -tu2 -j16 -N2 "$W/APVEC.816" | tr -d ' ')

# The vectors: C's mode's files of the scalar sets, but the arithmetic's in MBF40
mkdir "$W/VEC"
: >"$W/VEC.TXT"
for set in basic edge card; do
    for f in "$OOAP/vectors/$set"/*-ne-single-*.vec; do
        n=$(basename "$f")
        case $n in fld-* | ftoa-* | atof-*) ;; *-mbf40.vec) continue ;; esac
        mkdir -p "$W/VEC/$set"
        cp "$f" "$W/VEC/$set/$n"
        echo "VEC/$set/$n" >>"$W/VEC.TXT"
    done
done
nfiles=$(wc -l <"$W/VEC.TXT" | tr -d ' ')

fail=0
volume() { # volume IMG LIST: a volume holding the programs, the vectors and LIST as LIST.TXT
    "$W/mkfs.oofs" -q -s 2048K -b 1024 -n 2048 -L Tests -T 2026-12-04T12:00:00 "$1"
    for f in RUNNER.816 APVEC.816 APDIR.816 VEC.TXT; do "$W/oofs" "$1" cp "$W/$f" ":/$f"; done
    "$W/oofs" "$1" cp "$2" :/LIST.TXT
    "$W/oofs" "$1" mkdir :/VEC
    for set in basic edge card; do
        "$W/oofs" "$1" mkdir ":/VEC/$set"
        for f in "$W/VEC/$set"/*.vec; do "$W/oofs" "$1" cp "$f" ":/VEC/$set/$(basename "$f")"; done
    done
}

# With the card: the vectors, then the card held by another, then the measurement's runs
cat >"$W/on.txt" <<'LIST'
APVEC.816 vec VEC.TXT
APVEC.816 busy
APVEC.816 time none 1000
APVEC.816 time add 1000
APVEC.816 time mul 1000
APVEC.816 time div 1000
APDIR.816
LIST
volume "$W/ON.IMG" "$W/on.txt"
"$W/harness/oodosrun" -a "$OOE/$KIT" "$CARD" "$W/ON.IMG" "$STACK" >"$OUT/on.txt" 2>"$OUT/on-err.txt" ||
    { echo "FAIL: the harness, with the card"; cat "$OUT/on-err.txt"; fail=1; }
# the files with a wrong record, and the first few of each
grep -E '^VEC/.*(: record [0-9]+ |: [0-9]+ records, [1-9][0-9]* wrong$)' "$OUT/on.txt" | head -40 || true
total=$(sed -n 's/^apvec: \([0-9]*\) records in \([0-9]*\) files, \([0-9]*\) wrong$/\1 \2 \3/p' "$OUT/on.txt")
set -- $total
if [ $# -ne 3 ]; then
    echo "FAIL: APVEC.816 vec didn't finish:"
    sed -n '1,/^exit:/p' "$OUT/on.txt" | tail -20
    fail=1
elif [ "$2" -ne "$nfiles" ] || [ "$3" -ne 0 ] || [ "$1" -eq 0 ]; then
    echo "FAIL: the vectors: $1 records in $2 files of $nfiles, $3 wrong"
    fail=1
fi
records=${1:-0}
wrong=${3:-?}
grep -q '^exit: code 0 how 0$' "$OUT/on.txt" || { echo "FAIL: APVEC.816 vec didn't end with 0"; fail=1; }
# held: the holder's open 0; the child "OO-AP in use", ending with 1; then the holder's close 0
sed -n '/^run: APVEC.816 busy$/,/^exit:/p' "$OUT/on.txt" >"$W/busy.txt"
for l in 'apvec: open 0' 'OO-AP in use' 'apvec: the child ended 1' 'apvec: close 0' 'exit: code 0 how 0'; do
    grep -qx "$l" "$W/busy.txt" || { echo "FAIL: held by another, no \"$l\":"; cat "$W/busy.txt"; fail=1; }
done

# ooap_h_direct_wrappers: every check ok, and APDIR.816 ending with 0
sed -n '/^run: APDIR.816$/,/^exit:/p' "$OUT/on.txt" >"$W/direct.txt"
if grep -q '^apdir: FAIL' "$W/direct.txt" || ! grep -qx 'apdir: 0 failed' "$W/direct.txt" ||
    ! grep -qx 'exit: code 0 how 0' "$W/direct.txt"; then
    echo "FAIL: ooap_h_direct_wrappers:"
    cat "$W/direct.txt"
    fail=1
fi
direct=$(grep -c '^apdir: ok' "$W/direct.txt" || true)

# Without the card: "OO-AP required", and exit 1
printf 'APVEC.816 need\n' >"$W/off.txt"
volume "$W/OFF.IMG" "$W/off.txt"
"$W/harness/oodosrun" "$OOE/$KIT" "$CARD" "$W/OFF.IMG" "$STACK" >"$OUT/off.txt" 2>"$OUT/off-err.txt" ||
    { echo "FAIL: the harness, without the card"; cat "$OUT/off-err.txt"; fail=1; }
grep -qx 'OO-AP required' "$OUT/off.txt" && grep -qx 'exit: code 1 how 0' "$OUT/off.txt" &&
    ! grep -q '^apvec: held$' "$OUT/off.txt" ||
    { echo "FAIL: without the card, not \"OO-AP required\" and exit 1:"; cat "$OUT/off.txt"; fail=1; }

# The measurement: each operation's cycles less the empty loop's, a thousandth of it; and the library's size
cyc() { sed -n "s/^cycles: \([0-9]*\): APVEC.816 time $1 1000\$/\1/p" "$OUT/on-err.txt"; }
none=$(cyc none)
for op in add mul div; do
    c=$(cyc $op)
    if [ -n "$c" ] && [ -n "$none" ]; then
        echo "measured: ooap_$op, $(((c - none) / 1000)) cycles a call (1,000 calls: $c cycles, the empty loop's $none)"
    fi
done
for o in ooap ooapop; do
    echo "measured: the library, $o.o: $("$BIN/od65" --dump-segsize "$R/libwrk/oodos/$o.o" 2>/dev/null |
        sed -n 's/^ *\([A-Z]*\): *\([0-9][0-9]*\)$/\1 \2/p' | awk '$2 > 0 { printf "%s%s %s", s, $1, $2; s = ", " }') bytes"
done

if [ "$fail" -eq 0 ]; then
    echo "OO-AP from C: $records records in $nfiles files, $wrong wrong; held: \"OO-AP in use\"; none: \"OO-AP required\""
    echo "ooap_h_direct_wrappers: $direct checks ok"
else
    echo "OO-AP from C: FAILED"
fi
[ "$fail" -eq 0 ]

#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc issue 143: <sixel.h> (libsrc/oodos/sixel.c, sixquant.c), sixel images written from C, under OODOS 2.x on the
# emulated OO-2, on the card sixel-card.pin names with its kit (ci/fetch-card.sh --pin sixel-card.pin): an OODOS that
# draws sixel images (2.14), which card.pin's doesn't. SIXEL.816 (sixel.c), on a volume made as run.sh makes its own:
#
#   - run by the runner on COM1, "SIXEL file": each of its images (COLORS, TINY, TALL, BIG, Q444, Q888) as a sixel
#     string by sixel_write (BIG by sixel_begin, sixel_rows in pieces and sixel_end, an image larger than a bank) and as
#     the image it meant (an IDX file); and Q444's quantized pixels must each keep their colour. The volume read back
#     (oodosrun -v), each string is decoded by /usr/bin/sixel2png, a standard decoder, and every pixel must be its
#     colour as sixel carries it (sixcheck.py decode): pixels compared, never the files' bytes.
#   - then on the main screen's terminal (oodosrun -t), "SIXEL show": COLORS printed to stdout at the screen's top
#     left; layer 1 as it shows (oodosrun -L) must have every pixel of it, as OODOS takes its colours (sixcheck.py
#     layer).
#
# And a measurement, reported and never checked: the cycles of "SIXEL file", and the library's size (sixel.o's and
# sixquant.o's segments).
#
# Usage: test/oodos/sixel.sh BINDIR [OUTDIR]     OUTDIR keeps COM1's text, the harness's stderr and the files read back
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
[ -x /usr/bin/sixel2png ] || { echo "FAIL: no /usr/bin/sixel2png (libsixel's tools), the host's decoder"; exit 1; }
OOFS=$(sh "$R/ci/fetch-pin.sh" oofs)
CARD=$(sh "$R/ci/fetch-card.sh" --pin sixel-card.pin)
KIT=$(sh "$R/ci/fetch-card.sh" --pin sixel-card.pin --kit)
PIN=$(head -1 "$R/util/run816/ooe-6502.pin")
OOE=${OOCC_CACHE:-$HOME/.cache/oocc}/ooe-6502-$PIN
B816=$(mktemp -d "${TMPDIR:-/tmp}/oocc-sixel-run816.XXXXXX")
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-sixel.XXXXXX")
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
"$BIN/cl65" -t oodos -O -o "$W/SIXEL.816" "$H/sixel.c"
STACK=$(od -An -tu2 -j16 -N2 "$W/SIXEL.816" | tr -d ' ')

printf 'SIXEL.816 file\n' >"$W/list.txt"
"$W/mkfs.oofs" -q -s 2048K -b 1024 -n 2048 -L Tests -T 2026-12-04T12:00:00 "$W/TESTS.IMG"
for f in RUNNER.816 SIXEL.816; do "$W/oofs" "$W/TESTS.IMG" cp "$W/$f" ":/$f"; done
"$W/oofs" "$W/TESTS.IMG" cp "$W/list.txt" :/LIST.TXT

fail=0
"$W/harness/oodosrun" -t "T:/SIXEL.816 show" -L "$OUT/layer1.bin" -v "$W/AFTER.IMG" "$OOE/$KIT" "$CARD" \
    "$W/TESTS.IMG" "$STACK" >"$OUT/com1.txt" 2>"$OUT/err.txt" ||
    { echo "FAIL: the harness"; tail -40 "$OUT/err.txt"; fail=1; }
grep -qx 'sixel: files written' "$OUT/com1.txt" && grep -qx 'exit: code 0 how 0' "$OUT/com1.txt" ||
    { echo "FAIL: SIXEL.816 file didn't end well:"; cat "$OUT/com1.txt"; fail=1; }
grep '^sixel: Q444: ' "$OUT/com1.txt" || true

# The host's decoder: every image's pixels
if [ -f "$W/AFTER.IMG" ]; then
    for n in COLORS TINY TALL BIG Q444 Q888; do
        for e in SIX IDX; do
            "$W/oofs" "$W/AFTER.IMG" cp ":/$n.$e" "$OUT/$n.$e" 2>/dev/null || { echo "FAIL: no $n.$e"; fail=1; }
        done
        [ -f "$OUT/$n.SIX" ] && [ -f "$OUT/$n.IDX" ] || continue
        python3 -I "$H/sixcheck.py" decode "$OUT/$n.SIX" "$OUT/$n.IDX" || fail=1
    done
else
    echo "FAIL: the volume wasn't read back"
    fail=1
fi

# The screen: layer 1, COLORS at its top left
if [ -f "$OUT/layer1.bin" ] && [ -f "$OUT/COLORS.IDX" ]; then
    python3 -I "$H/sixcheck.py" layer "$OUT/layer1.bin" "$OUT/COLORS.IDX" || fail=1
else
    echo "FAIL: no layer 1 read from the screen"
    fail=1
fi

# The measurement: the run's cycles, and the library's size
c=$(sed -n 's/^cycles: \([0-9]*\): SIXEL.816 file$/\1/p' "$OUT/err.txt")
[ -z "$c" ] || echo "measured: SIXEL.816 file, $c cycles (six images written, two quantized, and their IDX files)"
for o in sixel sixquant; do
    echo "measured: the library, $o.o: $("$BIN/od65" --dump-segsize "$R/libwrk/oodos/$o.o" 2>/dev/null |
        sed -n 's/^ *\([A-Z]*\): *\([0-9][0-9]*\)$/\1 \2/p' | awk '$2 > 0 { printf "%s%s %s", s, $1, $2; s = ", " }') bytes"
done

if [ "$fail" -eq 0 ]; then
    echo "sixel images from C: six decoded by sixel2png, every pixel right; COLORS on the screen's layer 1, every pixel right"
else
    echo "sixel images from C: FAILED"
fi
[ "$fail" -eq 0 ]

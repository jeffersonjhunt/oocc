#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc C2: oodos's stage S1 trial built by oocc and run on the emulated OO-2 (plans/c2-oo2.md): the acceptance
# test of BRIEF's stage C2. liboofs (oofs at util/run816/oofs.pin) and the trial's shared sources (oodos at
# util/run816/oodos.pin: smoke.c, trial.c, print.c, s1.h) are built by cc65 with oocc's own main816.c
# and s1.s (test/oo2/s1/), linked with lib/oo2-medium.lib by lib/oo2.cfg, and run by oodos's harness
# (test/s1/run816.cpp, unchanged) on kit oo2/0.9 of ooe-6502 at util/run816/ooe-6502.pin. The run passes only if
# the harness's checks all hold: the image returns to the monitor, COM1's trial lines are the host's (the same
# sources built by the host's cc, host_ref.c), and the RAM device is the host's, byte for byte.
#
# The code is more than a bank, so each file's code goes in CODE (bank 1), BANK2CODE (bank 2, after the library and
# the data's image) or BANK3CODE (bank 3), packed by size, largest first (oo2.cfg; the code split's CODE2 and on
# are banks of their own, past these). The sizes, the cycles and the
# stack are printed, and kept in OUTDIR if one is given.
#
# C4(d): OOCC_MODEL=large builds the trial in the large data model (spec/abi-65816.md section 9,
# plans/c4-large-data.md): every C file with --model large, s1.s with __OOCC_LARGE__ defined, linked with
# lib/oo2-large.lib by lib/oo2-large.cfg, whose code banks are oo2.cfg's, so the files are packed as above. Its static
# data is in the data bank (4), and main816.c reaches the RAM device by C pointers. The checks are the same. Its code
# is larger than the small model's: with every liboofs file in it the image would be more than the harness takes
# (banks 1-3, $30000 bytes: oodos's run816.cpp), so liboofs is linked as a library, and only the files the trial
# calls are in the image and packed (worked out from the map; at this pin it calls none of manifest.c, single.c
# and types.c). liboofs's code is counted
# whole, as in the small model.
#
# Usage: test/oo2/s1.sh BINDIR [OUTDIR]
# OOCC_MODEL: medium, the default, or large
set -e
case ${OOCC_MODEL:-medium} in
    medium) MODEL= ; LIBNAME=oo2-medium ; CFGNAME=oo2 ; ASMODEL= ;;
    large) MODEL="--model large" ; LIBNAME=oo2-large ; CFGNAME=oo2-large ; ASMODEL="-D __OOCC_LARGE__=1" ;;
    *) echo "$0: OOCC_MODEL is medium or large, not '$OOCC_MODEL'" >&2; exit 2 ;;
esac
[ $# -ge 1 ] || { echo "usage: $0 BINDIR [OUTDIR]" >&2; exit 2; }
BIN=$(cd "$1" && pwd)
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$R/test/oo2/s1
[ -f "$R/lib/$LIBNAME.lib" ] && [ -f "$R/lib/$CFGNAME.cfg" ] ||
    { echo "no lib/$LIBNAME.lib or lib/$CFGNAME.cfg: build it with make lib" >&2; exit 2; }
OODOS=$(sh "$R/ci/fetch-pin.sh" oodos)
OOFS=$(sh "$R/ci/fetch-pin.sh" oofs)
S1=$OODOS/test/s1
PIN=$(head -1 "$R/util/run816/ooe-6502.pin")
OOE=${OOCC_CACHE:-$HOME/.cache/oocc}/ooe-6502-$PIN
[ -f "$OOE/.oocc-built" ] || sh "$R/ci/run816.sh" "$(mktemp -d)" >/dev/null
KIT=$OOE/oo2/0.9
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-s1.XXXXXX")
OUT=${2:-$W/out}
mkdir -p "$OUT"
J=$(nproc 2>/dev/null || echo 2)

# The harness, against the pinned test API
cmake -S "$R/test/oo2" -B "$W/harness" -DCMAKE_BUILD_TYPE=Release -Dooe-6502_DIR="$OOE/build" -DS1_SRC="$S1" \
    >"$W/harness.log" 2>&1 && cmake --build "$W/harness" -j"$J" >>"$W/harness.log" 2>&1 ||
    { cat "$W/harness.log"; echo "FAIL: the harness didn't build"; exit 1; }

# The host's reference: its COM1 lines and its RAM device
HOSTCC=${HOSTCC:-gcc}
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -I "$S1" -o "$W/host_ref" \
    "$S1/host_ref.c" "$S1/smoke.c" "$S1/trial.c" "$S1/print.c" "$OOFS"/lib/*.c "$OOFS/host/ramdev.c"
(cd "$W" && ./host_ref ref.img >ref.txt) || { echo "FAIL: the host's reference failed"; exit 1; }

# The trial by oocc: each C file compiled once to measure its code, then again into the segment chosen for it
CFLAGS="$MODEL -O --standard c99 -I $R/include -I $OOFS/include -I $OOFS/lib -I $S1"
SRCS="$OOFS/lib/*.c $S1/smoke.c $S1/trial.c $S1/print.c $T/main816.c"
: >"$W/sizes"
for f in $SRCS; do
    n=$(basename "$f" .c)
    # shellcheck disable=SC2086 # CFLAGS are words
    "$BIN/cc65" $CFLAGS -o "$W/$n.s" "$f" >"$W/$n.log" 2>&1 && "$BIN/ca65" -o "$W/$n.o" "$W/$n.s" >>"$W/$n.log" 2>&1 ||
        { cat "$W/$n.log"; echo "FAIL: $n didn't compile"; exit 1; }
    echo "$("$BIN/od65" --dump-segsize "$W/$n.o" | awk '$1 == "CODE:" { print $2 }') $f" >>"$W/sizes"
done
# shellcheck disable=SC2086 # ASMODEL is words
"$BIN/ca65" $ASMODEL -o "$W/s1asm.o" "$T/s1.s"

# link CFG MAP OUT: the trial's link. The small model links every object; the large one liboofs's as a library, so
# that only the files the trial calls are linked
LIBOBJS=
for f in $OOFS/lib/*.c; do LIBOBJS="$LIBOBJS $W/$(basename "$f" .c).o"; done
link() {
    if [ "$LIBNAME" = oo2-large ]; then
        rm -f "$W/oofs.lib"
        # shellcheck disable=SC2086 # LIBOBJS are words
        "$BIN/ar65" a "$W/oofs.lib" $LIBOBJS &&
            "$BIN/ld65" -C "$1" -m "$2" -o "$3" "$W/s1asm.o" "$W/smoke.o" "$W/trial.o" "$W/print.o" "$W/main816.o" \
                "$W/oofs.lib" "$R/lib/$LIBNAME.lib"
    else
        "$BIN/ld65" -C "$1" -m "$2" -o "$3" "$W"/*.o "$R/lib/$LIBNAME.lib"
    fi
}

# What bank 1 and bank 2 hold besides: a link with all the code in one place gives the startup's, the library's
# and the data's sizes
sed -e 's/BANK1: start = \$010000, size = \$10000/BANK1: start = $010000, size = $100000/' \
    -e 's/load = BANK[23], type = ro/load = BANK1, type = ro/' -e 's/load = BANK2, run/load = BANK1, run/' \
    "$R/lib/$CFGNAME.cfg" >"$W/measure.cfg"
link "$W/measure.cfg" "$W/measure.map" "$W/measure.bin" || { echo "FAIL: the trial didn't link"; exit 1; }
# the large model packs only the liboofs files the link took (the map's "oofs.lib(NAME.o):" lines)
if [ "$LIBNAME" = oo2-large ]; then
    sed -n 's/^.*oofs\.lib(\(.*\)\.o):$/\1/p' "$W/measure.map" >"$W/linked"
    [ -s "$W/linked" ] || { echo "FAIL: no liboofs file in the map"; exit 1; }
    awk -v d="$OOFS/lib/" 'NR == FNR { in_[$1] = 1; next }
        { f = $2; n = f; sub(/.*\//, "", n); sub(/\.c$/, "", n) }
        index(f, d) != 1 || (n in in_)' "$W/linked" "$W/sizes" >"$W/sizes.linked"
    mv "$W/sizes.linked" "$W/sizes"
fi
# a segment's size from the map's segment list (name, start, end, size in hex), 0 if it isn't there
seg() { echo $((0x$(awk -v s="$1" '$1 == s && NF >= 4 { v = $4 } END { print v != "" ? v : 0 }' "$W/measure.map"))); }
# bank 1 holds the startup and s1.s's code beside the files packed there
s1code=$("$BIN/od65" --dump-segsize "$W/s1asm.o" | awk '$1 == "CODE:" { print $2 }')
head1=$(( $(seg HEAD) + $(seg STARTUP) + s1code ))
bank2=$(( $(seg LIBCODE) + $(seg RODATA) + $(seg DATA) ))
# Largest first, each into the first bank with room. 64 bytes are left in each against a file's code coming out a
# little larger in its second compile (only its segment's name changes, so it shouldn't)
sort -rn "$W/sizes" | awk -v c1=$((65536 - head1 - 64)) -v c2=$((65536 - bank2 - 64)) -v c3=$((65536 - 64)) '
    BEGIN { cap[1] = c1; cap[2] = c2; cap[3] = c3 }
    { for (b = 1; b <= 3; b++) if (used[b] + $1 <= cap[b]) { used[b] += $1; print b, $2; next }
      print "none", $2 }' >"$W/plan"
if grep -q '^none ' "$W/plan"; then
    echo "FAIL: the code doesn't fit in banks 1-3: $(grep -c '^none ' "$W/plan") files left over"
    exit 1
fi
while read -r b f; do
    n=$(basename "$f" .c)
    case $b in 1) seg=CODE ;; 2) seg=BANK2CODE ;; 3) seg=BANK3CODE ;; esac
    # shellcheck disable=SC2086
    "$BIN/cc65" $CFLAGS --code-name "$seg" -o "$W/$n.s" "$f" >"$W/$n.log" 2>&1 &&
        "$BIN/ca65" -o "$W/$n.o" "$W/$n.s" >>"$W/$n.log" 2>&1 || { cat "$W/$n.log"; exit 1; }
done <"$W/plan"
link "$R/lib/$CFGNAME.cfg" "$OUT/s1.map" "$OUT/s1.bin" ||
    { echo "FAIL: the trial didn't link into banks 1-3"; exit 1; }

# The run
set +e
"$W/harness/s1run816" "$KIT" "$OUT/s1.bin" "$OUT" --expect "$W/ref.txt" --ref "$W/ref.img" >"$OUT/run.txt" 2>&1
rc=$?
set -e
cat "$OUT/run.txt"
fail=0
[ "$rc" -eq 0 ] && grep -q '^run816: all held' "$OUT/run.txt" || { echo "FAIL: the harness's checks"; fail=1; }
grep -q "ok   COM1's lines are the host's" "$OUT/run.txt" || { echo "FAIL: COM1's lines weren't compared"; fail=1; }
grep -q 'ok   the RAM device' "$OUT/run.txt" || { echo "FAIL: the RAM device wasn't compared"; fail=1; }

# The sizes: liboofs's code and constants, as BRIEF counts vbcc's
lib=0
ro=0
for f in "$OOFS"/lib/*.c; do
    n=$(basename "$f" .c)
    lib=$((lib + $("$BIN/od65" --dump-segsize "$W/$n.o" | awk '$1 ~ /^(CODE|BANK[23]CODE):$/ { s += $2 } END { print s + 0 }')))
    ro=$((ro + $("$BIN/od65" --dump-segsize "$W/$n.o" | awk '$1 == "RODATA:" { print $2 }')))
done
echo "liboofs: $lib bytes of code, $ro of constants; the image $(wc -c <"$OUT/s1.bin") bytes"
rm -rf "$W"
[ "$fail" -eq 0 ] && echo "oocc's S1 trial on the OO-2 (${OOCC_MODEL:-medium} model): passed"

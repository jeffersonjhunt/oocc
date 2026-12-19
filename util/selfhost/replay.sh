#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc on the OO-2 (plans/oocc-on-oo2.md, question 3): the OODOS heap's cycles on the 65816, from host malloc traces
# (mtrace.c) made again by REPLAY.816 (replay.c) under OODOS on the emulated OO-2, by test/oodos's harness and
# runner. Each file is run with -n (read only) and then for real: the heap's cycles are the second's less the
# first's. A measuring aid, not part of oocc's build or tests.
#
# Usage: util/selfhost/replay.sh TREE FILE...    (from the tree's top; TREE an oocc tree after make bin lib, whose
#        cl65 and oodos.lib build REPLAY.816; each FILE from replay.py, under 8 characters before its .RPL)
# Make a FILE:  gcc -O2 -shared -fPIC -o mtrace.so util/selfhost/mtrace.c -ldl
#               MTRACE=t.txt LD_PRELOAD=./mtrace.so bin/cc65 -t oodos -O -I src/common src/ld65/config.c
#               python3 -I util/selfhost/replay.py 0.48 t.txt CC65.RPL
set -e
# No host time in what is made here (oocc#106): ca65, cc65, ar65 and (from oofs#8) oofs record SOURCE_DATE_EPOCH's
# time, 2026-12-04 12:00:00 UTC (the harness's clock), unless it is set already
export SOURCE_DATE_EPOCH="${SOURCE_DATE_EPOCH:-1796385600}"
[ $# -ge 2 ] || { echo "usage: $0 TREE FILE..." >&2; exit 2; }
T=$(cd "$1" && pwd); shift
R=$(pwd)
H=$R/test/oodos
OOFS=$(sh "$R/ci/fetch-pin.sh" oofs)
CARD=$(sh "$R/ci/fetch-card.sh")
KIT=$(sh "$R/ci/fetch-card.sh" --kit)
PIN=$(head -1 "$R/util/run816/ooe-6502.pin")
OOE=${OOCC_CACHE:-$HOME/.cache/oocc}/ooe-6502-$PIN
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-replay.XXXXXX")
trap 'rm -rf "$W"' EXIT
[ -f "$OOE/.oocc-built" ] || sh "$R/ci/run816.sh" "$W/run816" >/dev/null

cmake -S "$H" -B "$W/harness" -DCMAKE_BUILD_TYPE=Release -Dooe-6502_DIR="$OOE/build" >"$W/harness.log" 2>&1 &&
    cmake --build "$W/harness" >>"$W/harness.log" 2>&1 || { cat "$W/harness.log"; exit 1; }
cc -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -o "$W/mkfs.oofs" \
    "$OOFS/cmd/mkfs.c" "$OOFS"/lib/*.c "$OOFS"/host/*.c
cc -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -I "$OOFS/cmd" -I "$OOFS/fuse" \
    -o "$W/oofs" "$OOFS/cmd/oofs.c" "$OOFS/cmd/vol.c" "$OOFS/cmd/osg.c" "$OOFS/cmd/bundle.c" "$OOFS/fuse/fmap.c" \
    "$OOFS"/lib/*.c "$OOFS"/host/*.c
"$T/bin/cl65" -t oodos -O -o "$W/RUNNER.816" "$H/runner.c"
"$T/bin/cl65" -t oodos -O -o "$W/REPLAY.816" "$R/util/selfhost/replay.c"

"$W/mkfs.oofs" -q -s 6144K -b 1024 -n 2048 -L Replay -T 2026-12-09T12:00:00 "$W/TESTS.IMG"
: >"$W/LIST.TXT"
for f in "$@"; do
    n=$(basename "$f" | tr a-z A-Z)
    "$W/oofs" "$W/TESTS.IMG" cp "$f" ":/$n"
    printf 'REPLAY.816 -n %s\nREPLAY.816 %s\n' "$n" "$n" >>"$W/LIST.TXT"
done
for f in RUNNER.816 REPLAY.816 LIST.TXT; do "$W/oofs" "$W/TESTS.IMG" cp "$W/$f" ":/$f"; done
STACK=$(od -An -tu2 -j16 -N2 "$W/REPLAY.816" | tr -d ' ')
"$W/harness/oodosrun" -x 40000000000 "$OOE/$KIT" "$CARD" "$W/TESTS.IMG" "$STACK" >"$W/com1.txt" 2>"$W/err.txt" ||
    { cat "$W/com1.txt" "$W/err.txt"; exit 1; }
cat "$W/com1.txt"
grep '^cycles:' "$W/err.txt"
# The heap's cycles: each real run's less its -n run's
grep '^cycles:' "$W/err.txt" | awk '{ c = $2; sub(":", "", c) }
    $4 == "-n" { dry[$5] = c; next } { printf "heap: %s: %d cycles\n", $4, c - dry[$4] }'

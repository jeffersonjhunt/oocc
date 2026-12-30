#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oodos_tools_find_the_library (oocc issue 276): CC65.816, CA65.816 and LD65.816 on OODOS find the headers, the
# library and the link config in SYSTEM:/System/Library by default, with no -I, -L, --cfg-path or variable, as a
# program is built on the OO-2 itself (doc/oodos.md).
#
# On the emulated OO-2, on the card card.pin names, its system volume SYSTEM.OOF changed as oodos's card rule lays it
# out from OODOS 2.18 (oodos#291): the three tools (src/oodos-tools.sh) in SYSTEM:/System/Commands, and the library
# src/oodos-library.sh writes in SYSTEM:/System/Library. The harness takes SYSTEM.OOF from the card (oodosrun -g),
# oofs's tool adds the files, and the harness boots the card with it in SYSTEM.OOF's place (oodosrun -s). The card's
# Environment sets no OOCC_ variable, and nothing is beside the tools in /System/Commands that they would find there.
#
# From T:/WORK, which holds HELLO.C alone (it includes <stdio.h> and <oodos.h>), RUNNER.816 runs:
#
#   SYSTEM:/System/Commands/CC65.816 -t oodos -O -o HELLO.S HELLO.C
#   SYSTEM:/System/Commands/CA65.816 -t oodos -o HELLO.O HELLO.S       (cc65's output asks for .macpack longbranch)
#   SYSTEM:/System/Commands/LD65.816 -t oodos -o HELLO.816 HELLO.O oodos.lib
#   HELLO.816
#
# Each must end with code 0, and HELLO.816 must say its line. No run may hang or reach its stack's bottom.
#
# Usage: test/oodos/lib.sh BINDIR [OUTDIR]     OUTDIR keeps COM1's text and the harness's stderr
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
OOFS=$(sh "$R/ci/fetch-pin.sh" oofs)
CARD=$(sh "$R/ci/fetch-card.sh")
KIT=$(sh "$R/ci/fetch-card.sh" --kit)
PIN=$(head -1 "$R/util/run816/ooe-6502.pin")
OOE=${OOCC_CACHE:-$HOME/.cache/oocc}/ooe-6502-$PIN
B816=$(mktemp -d "${TMPDIR:-/tmp}/oocc-lib-run816.XXXXXX")
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-lib.XXXXXX")
trap 'rm -rf "$W" "$B816"' EXIT
[ -f "$OOE/.oocc-built" ] || sh "$R/ci/run816.sh" "$B816" >/dev/null
OUT=${2:-$W/out}
mkdir -p "$OUT"
HOSTCC=${HOSTCC:-gcc}

# The harness, and oofs's tools (as env.sh builds them)
cmake -S "$H" -B "$W/harness" -DCMAKE_BUILD_TYPE=Release -Dooe-6502_DIR="$OOE/build" >"$W/harness.log" 2>&1 &&
    cmake --build "$W/harness" >>"$W/harness.log" 2>&1 || { cat "$W/harness.log"; echo "FAIL: the harness"; exit 1; }
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -o "$W/mkfs.oofs" \
    "$OOFS/cmd/mkfs.c" "$OOFS"/lib/*.c "$OOFS"/host/*.c
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -I "$OOFS/cmd" -I "$OOFS/fuse" \
    -o "$W/oofs" "$OOFS/cmd/oofs.c" "$OOFS/cmd/vol.c" "$OOFS/cmd/osg.c" "$OOFS/cmd/bundle.c" "$OOFS/fuse/fmap.c" \
    "$OOFS"/lib/*.c "$OOFS"/host/*.c

# The runner, the tools and the library
"$BIN/cl65" -t oodos -O -o "$W/RUNNER.816" "$H/runner.c"
sh "$R/src/oodos-tools.sh" "$W/tools" >"$W/tools.log" 2>&1 ||
    { cat "$W/tools.log"; echo "FAIL: src/oodos-tools.sh"; exit 1; }
sh "$R/src/oodos-library.sh" "$W/Library" >"$W/library.log" 2>&1 ||
    { cat "$W/library.log"; echo "FAIL: src/oodos-library.sh"; exit 1; }
cat >"$W/hello.c" <<'EOF'
#include <stdio.h>
#include <oodos.h>
int main (void) { puts ("hello from HELLO.816"); return 0; }
EOF

# The test volume: the runner, its list, and WORK/HELLO.C
V=$W/TESTS.IMG
"$W/mkfs.oofs" -q -s 2048K -b 1024 -n 2048 -L Tests -T 2026-12-04T12:00:00 "$V"
"$W/oofs" "$V" mkdir :/WORK
"$W/oofs" "$V" cp "$W/RUNNER.816" :/RUNNER.816
"$W/oofs" "$V" cp "$W/hello.c" :/WORK/HELLO.C
C=SYSTEM:/System/Commands
cat >"$W/LIST.TXT" <<EOF
cd T:/WORK
$C/CC65.816 -t oodos -O -o HELLO.S HELLO.C
$C/CA65.816 -t oodos -o HELLO.O HELLO.S
$C/LD65.816 -t oodos -o HELLO.816 HELLO.O oodos.lib
HELLO.816
EOF
"$W/oofs" "$V" cp "$W/LIST.TXT" :/LIST.TXT

# The system volume: the card's, with the tools in /System/Commands and the library in /System/Library
"$W/harness/oodosrun" -g "$W/SYSTEM.OOF" "$OOE/$KIT" "$CARD" "$V" 4096 ||
    { echo "FAIL: SYSTEM.OOF not taken from the card"; exit 1; }
for t in CC65 CA65 LD65; do "$W/oofs" "$W/SYSTEM.OOF" cp "$W/tools/$t.816" ":/System/Commands/$t.816"; done
"$W/oofs" "$W/SYSTEM.OOF" cp -r "$W/Library" :/System/Library

# Each run's stack from its file's header (oodosrun -d: DIR/PATH, PATH as LIST.TXT names it): CC65.816's is
# 16,384 bytes, the others' the default. HELLO.816 is made on the OO-2, so the host's build of it stands in.
mkdir -p "$W/stacks/$C"
for t in CC65 CA65 LD65; do cp "$W/tools/$t.816" "$W/stacks/$C/$t.816"; done
"$BIN/cl65" -t oodos -O -o "$W/stacks/HELLO.816" "$W/hello.c"

fail=0
bad() { echo "FAIL: $*"; fail=1; }
"$W/harness/oodosrun" -s "$W/SYSTEM.OOF" -d "$W/stacks" "$OOE/$KIT" "$CARD" "$V" 4096 >"$OUT/com1.txt" \
    2>"$OUT/err.txt" || { echo "FAIL: the harness"; tail -40 "$OUT/err.txt"; fail=1; }

# what RUN (a LIST.TXT line) said, its exit line left out
said() { awk -v r="run: $1" '$0 == r { on = 1; next } on && /^exit: / { exit } on' "$OUT/com1.txt"; }
# its exit line
ended() { awk -v r="run: $1" '$0 == r { on = 1; next } on && /^exit: / { print; exit }' "$OUT/com1.txt"; }
# done0 RUN: RUN ended with code 0
done0() {
    e=$(ended "$1")
    [ "$e" = "exit: code 0 how 0" ] ||
        { bad "$1: '$e', not 'exit: code 0 how 0'; it said:"; said "$1" | sed 's/^/    /'; }
}

if grep 'reached its bottom' "$OUT/err.txt"; then
    bad "a run's stack reached its bottom"
fi
done0 "$C/CC65.816 -t oodos -O -o HELLO.S HELLO.C"
done0 "$C/CA65.816 -t oodos -o HELLO.O HELLO.S"
done0 "$C/LD65.816 -t oodos -o HELLO.816 HELLO.O oodos.lib"
done0 "HELLO.816"
said "HELLO.816" | grep -qxF "hello from HELLO.816" ||
    { bad "HELLO.816 didn't say 'hello from HELLO.816'; it said:"; said "HELLO.816" | sed 's/^/    /'; }

if [ "$fail" -eq 0 ]; then
    echo "oodos_tools_find_the_library: passed"
else
    echo "oodos_tools_find_the_library: FAILED"
    exit 1
fi

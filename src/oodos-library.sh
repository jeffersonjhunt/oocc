#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# The system card's library (oocc#276): what CC65.816, CA65.816 and LD65.816 (src/oodos-tools.sh) need to build a
# program on the OO-2, laid out as they look for it by default, in SYSTEM:/System/Library. oodos's card rule copies
# the folder this writes to SYSTEM:/System/Library at its oocc pin (oodos#291).
#
#   include/   the C and Objective-C headers, as include/ in the tree (Foundation/, objc/ and the rest)   cc65
#   asminc/    the assembler's macro packages and includes, as asminc/ (cc65's output asks for longbranch)  ca65
#   lib/       oodos.lib, the library a program for OODOS links                                           ld65
#   cfg/       oodos.cfg, the link config ld65 -t oodos reads, and oodos-bank.cfg (--bank-align's)         ld65
#
# Usage: src/oodos-library.sh [OUTDIR]     (from the tree's top, after make lib; OUTDIR is oodos/Library by default)
# OUTDIR is made again from nothing, so it holds these files alone.
set -e
T=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$T/oodos/Library}
for f in lib/oodos.lib lib/oodos.cfg lib/oodos-bank.cfg; do
    [ -f "$T/$f" ] || { echo "$0: no $f: build it with make lib" >&2; exit 2; }
done
rm -rf "$OUT"
mkdir -p "$OUT/lib" "$OUT/cfg"
cp -R "$T/include" "$OUT/include"
cp -R "$T/asminc" "$OUT/asminc"
cp "$T/lib/oodos.lib" "$OUT/lib/"
cp "$T/lib/oodos.cfg" "$T/lib/oodos-bank.cfg" "$OUT/cfg/"
echo "$OUT: $(find "$OUT" -type f | wc -l | tr -d ' ') files, $(find "$OUT" -type f -exec cat {} + | wc -c | tr -d ' ') bytes"

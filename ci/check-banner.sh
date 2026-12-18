#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc C0 (U2), its own version since the clean fork (plans/clean-fork.md, the owner's answer 4): every built tool's
# --version must be "<tool> (oocc) <version> - Git <sha>", as src/common/version.c makes it: the tool's own name, then
# "(oocc)" and the version (VER_MAJOR, VER_MINOR and VER_PATCH there), and no "V2.19" or "altered cc65".
# Usage: ci/check-banner.sh [BINDIR]   (default: bin, beside this script's parent)
# Fails if any tool's banner isn't that, and if no tool was found at all: zero examined is not a pass.

VC=$(dirname "$0")/../src/common/version.c
ver() { sed -n "s/^#define VER_$1  *\([0-9][0-9]*\)U*\$/\1/p" "$VC"; }
VERSION=$(ver MAJOR).$(ver MINOR).$(ver PATCH)
case $VERSION in
    *[0-9].*[0-9].*[0-9]) ;;
    *) echo "FAIL: no version in $VC (VER_MAJOR, VER_MINOR, VER_PATCH): '$VERSION'"; exit 1 ;;
esac
BIN=${1:-$(dirname "$0")/../bin}
n=0
bad=0
for t in "$BIN"/*; do
    [ -f "$t" ] || continue
    n=$((n + 1))
    name=$(basename "$t")
    case $name in
        ar65) v=$("$t" V 2>&1) ;;          # ar65 takes operations, not options
        *)    v=$("$t" --version 2>&1) ;;
    esac
    case $v in
        "$name (oocc) $VERSION - Git "?*) echo "ok   $v" ;;
        *)                                echo "FAIL $name: $v"; bad=$((bad + 1)) ;;
    esac
done
if [ $n -eq 0 ]; then
    echo "FAIL: no tools in $BIN"
    exit 1
fi
echo "$n tool(s), $bad without \"<tool> (oocc) $VERSION - Git <sha>\""
[ $bad -eq 0 ]

#!/bin/sh
# oocc C0 (U2): every built tool's --version must say it is oocc, an altered cc65, as the zlib licence asks.
# Usage: ci/check-banner.sh [BINDIR]   (default: bin, beside this script's parent)
# Fails if any tool's banner lacks "oocc", and if no tool was found at all: zero examined is not a pass.

BIN=${1:-$(dirname "$0")/../bin}
n=0
bad=0
for t in "$BIN"/*; do
    [ -f "$t" ] || continue
    n=$((n + 1))
    case $(basename "$t") in
        ar65) v=$("$t" V 2>&1) ;;          # ar65 takes operations, not options
        *)    v=$("$t" --version 2>&1) ;;
    esac
    case $v in
        *oocc*) echo "ok   $v" ;;
        *)      echo "FAIL $(basename "$t"): $v"; bad=$((bad + 1)) ;;
    esac
done
if [ $n -eq 0 ]; then
    echo "FAIL: no tools in $BIN"
    exit 1
fi
echo "$n tool(s), $bad without the oocc mark"
[ $bad -eq 0 ]

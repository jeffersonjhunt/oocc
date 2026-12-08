#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# Check out a sibling repository at the commit util/run816/NAME.pin names, once per pin, under $OOCC_CACHE (default
# ~/.cache/oocc), and print its path (plans/c2-oo2.md, answer 2). The checkout is only read.
#
# Usage: ci/fetch-pin.sh NAME          NAME: oodos or oofs
#   <NAME>_URL (OODOS_URL, OOFS_URL)   where to clone it from (default: origin's URL with oocc replaced by NAME)
set -e
[ $# -eq 1 ] || { echo "usage: $0 NAME" >&2; exit 2; }
NAME=$1
HERE=$(cd "$(dirname "$0")/.." && pwd)
PINF=$HERE/util/run816/$NAME.pin
[ -f "$PINF" ] || { echo "fetch-pin.sh: no $PINF" >&2; exit 2; }
PIN=$(head -1 "$PINF")
CACHE=${OOCC_CACHE:-$HOME/.cache/oocc}
SRC=$CACHE/$NAME-$PIN
if [ ! -f "$SRC/.oocc-fetched" ]; then
    # NAME_URL: upper case, '-' as '_' (ooe-6502's would be OOE_6502_URL)
    V=$(echo "$NAME" | tr 'a-z-' 'A-Z_')
    case "$V" in *[!A-Z0-9_]*) echo "fetch-pin.sh: bad name $NAME" >&2; exit 2 ;; esac
    eval "URL=\${${V}_URL:-}"
    if [ -z "$URL" ]; then
        O=$(git -C "$HERE" remote get-url origin 2>/dev/null) || { echo "fetch-pin.sh: no origin: set the URL" >&2; exit 1; }
        URL=$(echo "$O" | sed "s#/oocc\(\.git\)*\$#/$NAME.git#")
    fi
    rm -rf "$SRC"
    mkdir -p "$CACHE"
    echo "fetch-pin.sh: $NAME $PIN from $URL" >&2
    git clone -q --no-checkout "$URL" "$SRC" >&2
    git -C "$SRC" checkout -q "$PIN" >&2
    touch "$SRC/.oocc-fetched"
fi
echo "$SRC"

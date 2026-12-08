#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# Build run816 (util/run816) against ooe-6502 at the commit util/run816/ooe-6502.pin names, and print run816's
# path. ooe-6502 is cloned and built once per pin, under $OOCC_CACHE (default ~/.cache/oocc); only its test API
# target is built.
#
# Usage: ci/run816.sh OUTDIR
#   OOE6502_URL  where to clone ooe-6502 from (default: origin's URL with oocc replaced by ooe-6502)

set -e
[ $# -eq 1 ] || { echo "usage: $0 OUTDIR" >&2; exit 2; }
OUT=$1
HERE=$(cd "$(dirname "$0")/.." && pwd)
PIN=$(head -1 "$HERE/util/run816/ooe-6502.pin")
CACHE=${OOCC_CACHE:-$HOME/.cache/oocc}
SRC=$CACHE/ooe-6502-$PIN
J=$(nproc 2>/dev/null || echo 2)

if [ ! -f "$SRC/.oocc-built" ]; then
    if [ -z "$OOE6502_URL" ]; then
        O=$(git -C "$HERE" remote get-url origin 2>/dev/null) || { echo "run816.sh: no origin: set OOE6502_URL" >&2; exit 1; }
        OOE6502_URL=$(echo "$O" | sed 's#/oocc\(\.git\)*$#/ooe-6502.git#')
    fi
    rm -rf "$SRC"
    mkdir -p "$CACHE"
    echo "run816.sh: ooe-6502 $PIN from $OOE6502_URL" >&2
    git clone -q --no-checkout "$OOE6502_URL" "$SRC" >&2
    git -C "$SRC" checkout -q "$PIN" >&2
    cmake -S "$SRC" -B "$SRC/build" -DCMAKE_BUILD_TYPE=Release -DEMU_BUILD_TESTS=ON -DEMU_SANITIZE=OFF \
          -DEMU_COVERAGE=OFF >&2
    cmake --build "$SRC/build" --target emu_test_api -j"$J" >&2
    touch "$SRC/.oocc-built"
fi

cmake -S "$HERE/util/run816" -B "$OUT" -DCMAKE_BUILD_TYPE=Release -Dooe-6502_DIR="$SRC/build" >&2
cmake --build "$OUT" -j"$J" >&2
echo "$OUT/run816"

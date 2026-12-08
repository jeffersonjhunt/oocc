#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# Build and run stack.s in each style and test; print exit code, cycles and sizes.
# Usage: test/oocc/measure/measure.sh RUN816 BINDIR
set -e
RUN816=$1; BIN=$2
H=$(cd "$(dirname "$0")" && pwd)
W=$(mktemp -d "${TMPDIR:-/tmp}/measure.XXXXXX")
for t in 1 2 3; do
    for s in 1 2 3; do
        [ $t = 2 ] && [ $s = 3 ] && continue    # sum's first argument in A changes nothing measured here
        size=$("$BIN/ca65" --cpu 65816 -D STYLE=$s -D TEST=$t -o "$W/m.o" "$H/stack.s" 2>&1)
        "$BIN/ld65" -C "$H/stack.cfg" -o "$W/m.bin" "$W/m.o"
        set +e
        "$RUN816" -c -x 100000000 "$W/m.bin" 2>"$W/err"; rc=$?
        set -e
        echo "test $t style $s: exit $rc, $(cat "$W/err"), $size"
    done
done
rm -rf "$W"

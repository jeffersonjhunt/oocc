#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc C4(c): the far memcpy measurement (plans/c4-large-data.md, C4(c) point 5). farmove.c is built in the large
# data model with -O and linked with lib/native816-large.lib and, but for "lib", one of the memcpys here in place of
# the library's: lib, the library's (answer 4 (c), string/farmove.inc: the same as c since the owner's "i"); a, a
# stub in the data bank (4 (a)); b, a word loop (4 (b)); c, 4 (c) tightened; n, one that copies nothing. Each is run
# with 100 and with 2,100 calls, and the difference over 2,000 is the cycles a call: the loop, the arguments, the
# JSL, the copy and the return. (run816's totals are rounded to its 2,000-cycle slices by the program's host
# requests at its exit, so a smaller difference isn't exact.) The loop alone is printed first, to be taken off.
#
# Usage: test/oocc/measure/farmove.sh RUN816 BINDIR
set -e
[ $# -eq 2 ] || { echo "usage: $0 RUN816 BINDIR" >&2; exit 2; }
RUN816=$1
BIN=$2
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../../.." && pwd)
L=$R/lib
[ -f "$L/native816-large.lib" ] || { echo "no lib/native816-large.lib: make -C libsrc native816" >&2; exit 2; }
W=$(mktemp -d "${TMPDIR:-/tmp}/farmove.XXXXXX")

# cycles VARIANT N CROSS REPS [OPTION]: run816's cycle count for the whole run
cycles() {
    # shellcheck disable=SC2086 # the option is a word, or none
    "$BIN/cc65" --native816 --data-model large -O -I "$R/include/native816" $5 -DN="$2" -DCROSS="$3" -DREPS="$4" \
        -o "$W/t.s" "$H/farmove.c"
    "$BIN/ca65" -o "$W/t.o" "$W/t.s"
    if [ "$1" = lib ]; then
        "$BIN/ld65" -C "$L/native816-large.cfg" -o "$W/t.bin" "$W/t.o" "$L/native816-large.lib"
    else
        "$BIN/ca65" -o "$W/v.o" "$H/farmove_$1.s"
        "$BIN/ld65" -C "$L/native816-large.cfg" -o "$W/t.bin" "$W/t.o" "$W/v.o" "$L/native816-large.lib"
    fi
    "$RUN816" -x 0 -c "$W/t.bin" 2>&1 >/dev/null | sed -n 's/ cycles$//p'
}
# per VARIANT N CROSS [OPTION]: cycles a call, to a tenth
per() {
    c1=$(cycles "$1" "$2" "$3" 100 "$4")
    c2=$(cycles "$1" "$2" "$3" 2100 "$4")
    t=$((c2 - c1))
    echo "$((t / 2000)).$((t % 2000 * 10 / 2000))"
}
echo "the loop alone: $(per n 1 0 -DEMPTY); a call of a memcpy that copies nothing: $(per n 1 0)"
for cross in 0 1; do
    for n in 1 16 256 4096; do
        echo "$([ "$cross" = 1 ] && echo across || echo within) banks, $n bytes:" \
            "a $(per a "$n" "$cross") b $(per b "$n" "$cross") lib $(per lib "$n" "$cross") c $(per c "$n" "$cross")"
    done
done
rm -rf "$W"

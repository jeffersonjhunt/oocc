#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc 1.5: <far.h>'s functions, _fmemchr() to _fstrstr() (spec/abi-65816.md 9.10), one object each, for a model's
# library. In MEDIUM (and SMALL, if it is built) each is LARGE's routine of the same work under its far name: the C
# ones (_f*.c) OOCLib's, compiled with --model large, the assembly ones (_f*.s) string/'s, assembled as LARGE's; and
# none imports LARGE's marker (__oocc_model_large), which the compiler's output does and is taken out here, as the
# routines keep the freestanding library's guarantee (9.7) and run in any model. In LARGE each is its plain function
# under a second name (large/*.s).
#
# Usage: sh libsrc/far/build.sh MODEL BINDIR OUTDIR     MODEL: medium or large; the objects are written to OUTDIR
set -e
[ $# -eq 3 ] || { echo "usage: $0 medium|large BINDIR OUTDIR" >&2; exit 2; }
H=$(cd "$(dirname "$0")" && pwd)
BIN=$(cd "$2" && pwd)
mkdir -p "$3"
OUT=$(cd "$3" && pwd)
case $1 in
    medium)
        for c in "$H"/_f*.c; do
            n=$(basename "$c" .c)
            "$BIN/cc65" --model large -O --code-name LIBCODE --standard c99 -I "$H/../../include" -o "$OUT/$n.s" "$c"
            grep -q '^	\.forceimport	__oocc_model_large$' "$OUT/$n.s" ||
                { echo "$0: $n.s imports no __oocc_model_large to take out" >&2; exit 1; }
            sed '/^	\.forceimport	__oocc_model_large$/d' "$OUT/$n.s" >"$OUT/$n.tmp"
            mv "$OUT/$n.tmp" "$OUT/$n.s"
            "$BIN/ca65" -o "$OUT/$n.o" "$OUT/$n.s"
        done
        for s in "$H"/_f*.s; do
            "$BIN/ca65" -o "$OUT/$(basename "$s" .s).o" "$s"
        done ;;
    large)
        for s in "$H"/large/_f*.s; do
            "$BIN/ca65" -o "$OUT/$(basename "$s" .s).o" "$s"
        done ;;
    *) echo "$0: MODEL is medium or large, not '$1'" >&2; exit 2 ;;
esac

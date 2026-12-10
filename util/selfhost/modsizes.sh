#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc on the OO-2, a study (plans/oocc-on-oo2.md): compile every module of the host tools (src/common, src/cc65,
# src/ca65, src/ld65) as OODOS code, with cc65 -t oodos -O (the large data model), and report each module's
# result and its segments' sizes. A measurement, not a test: nothing here is checked against a figure.
#
# Usage: util/selfhost/modsizes.sh OUTDIR [DIR ...]      (from the tree's top, after make bin lib)
# Writes OUTDIR/<dir>/<module>.{s,o,err} and prints one line per module:
#   dir module status code rodata data bss zp
set -u
out=$1; shift
[ $# -gt 0 ] || set -- common cc65 ca65 ld65
top=$(pwd)
for d in "$@"; do
    mkdir -p "$out/$d"
    for c in src/$d/*.c; do
        m=$(basename "$c" .c)
        s="$out/$d/$m.s"; o="$out/$d/$m.o"; e="$out/$d/$m.err"
        if ! "$top/bin/cc65" -t oodos -O -I src/common -I "src/$d" -I include -o "$s" "$c" >"$e" 2>&1; then
            echo "$d $m cc-fail"; continue
        fi
        if ! "$top/bin/ca65" -t oodos -o "$o" "$s" >>"$e" 2>&1; then
            echo "$d $m as-fail"; continue
        fi
        "$top/bin/od65" --dump-segsize "$o" | awk -v d="$d" -v m="$m" '
            /^ *[A-Z_0-9]+:/ { n=$1; sub(":","",n); v=$2; seg[n]=v }
            END {
                code=0; for (k in seg) if (k ~ /CODE/) code += seg[k]
                printf "%s %s ok %d %d %d %d %d\n", d, m, code, seg["RODATA"] + 0, seg["DATA"] + 0,
                       seg["BSS"] + 0, seg["ZEROPAGE"] + 0
            }'
    done
done

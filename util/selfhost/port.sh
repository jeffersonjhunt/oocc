#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc on the OO-2, a study (plans/oocc-on-oo2.md): build ca65 and ld65 as 65816 programs for run816, to measure
# them. Not part of oocc's build or tests, and nothing here changes oocc.
#
# It copies src/common, src/ca65 and src/ld65 into WORKDIR (the study's port.patch is gone: its changes are in src/
# or no longer needed, 1.5 unit 9; src/oodos-tools.sh builds the tools as OODOS programs), compiles every module
# with cc65 --model large -O, packs the modules into code segments of at most about 60 KB (first fit, largest
# first: CODE, CODE2, CODE3 ...), and links each tool with lib/oocc-large.lib by lib/run816-large.cfg. shim/
# supplies what OOCLib lacks for run816 (access, isatty, stat, getpid, realpath) and a heap over run816's banks 4
# and 7-15 in place of the library's one bank (shim/heap.c), which says at exit how much it took.
#
# Usage: util/selfhost/port.sh WORKDIR        (from the tree's top, after make bin lib)
# Writes WORKDIR/ca65.bin and WORKDIR/ld65.bin, each with a map (.map) and labels (.lbl). Run them with run816,
# in a folder holding their inputs, e.g.
#   run816 -c WORKDIR/ld65.bin -C free-large.cfg -o out.bin entry.o t.o oocc-free-large.lib
# ca65 needs the folder of asminc/ (its macro packages) by -I, since it can't find its own path under run816.
set -e
[ $# -eq 1 ] || { echo "usage: $0 WORKDIR" >&2; exit 2; }
T=$(pwd)
H=$T/util/selfhost
mkdir -p "$1"
O=$(cd "$1" && pwd)
rm -rf "$O/src"
mkdir -p "$O/src"
cp -r src/common src/ca65 src/ld65 "$O/src/"
cp -r "$H/shim" "$O/src/shim"

common_ld65="abend addrsize alignment assertion chartype check cmdline coll consprop exprdefs fileid filetype fname
gentype hashfunc hashtab print searchpath strbuf strpool strutil target version xmalloc xsprintf"
common_ca65="abend addrsize alignment assertion bitops capability chartype check cmdline coll consprop cpu debugflag
exprdefs filestat fname gentype hashfunc hashtab intstack mmodel print searchpath segnames shift strbuf strpool
strutil target tgttrans version xmalloc xsprintf"

# tool MODULES...: compile, pack and link one tool
tool() {
    t=$1; shift
    w=$O/$t.wrk
    rm -rf "$w"; mkdir -p "$w"
    cd "$O/src"
    # once into CODE, for the sizes
    for c in "$@"; do
        n=$(echo "$c" | tr / -); n=${n%.c}
        "$T/bin/cc65" --model large -O -I common -I "$(dirname "$c")" -I shim/include -I "$T/include" \
            -o "$w/$n.s" "$c" 2>"$w/$n.err" || { cat "$w/$n.err" >&2; exit 1; }
        "$T/bin/ca65" -o "$w/$n.o" "$w/$n.s"
        echo "$("$T/bin/od65" --dump-segsize "$w/$n.o" | awk '/CODE:/{print $2}') $c" >> "$w/sizes.raw"
    done
    sort -rn "$w/sizes.raw" > "$w/sizes.txt"
    awk '{ for (i = 1; i <= 8; i++) if (u[i] + $1 <= 61000) {
               u[i] += $1; print (i == 1 ? "CODE" : "CODE" i), $2; break } }' \
        "$w/sizes.txt" > "$w/pack.txt"
    while read -r seg c; do
        n=$(echo "$c" | tr / -); n=${n%.c}
        "$T/bin/cc65" --model large -O --code-name "$seg" -I common -I "$(dirname "$c")" -I shim/include \
            -I "$T/include" -o "$w/$n.s" "$c" 2>"$w/$n.err" || { cat "$w/$n.err" >&2; exit 1; }
        "$T/bin/ca65" -o "$w/$n.o" "$w/$n.s"
    done < "$w/pack.txt"
    "$T/bin/ld65" -C "$T/lib/run816-large.cfg" -m "$O/$t.map" -Ln "$O/$t.lbl" -o "$O/$t.bin" "$w"/*.o \
        "$T/lib/oocc-large.lib"
    echo "$t: $(cut -d' ' -f1 "$w/pack.txt" | sort | uniq -c | tr -s ' \n' ' ')"
    cd "$T"
}

shims="shim/access.c shim/heap.c shim/isatty.c shim/posix.c"
tool ld65 $(cd "$O/src" && ls ld65/*.c) $(for m in $common_ld65; do echo "common/$m.c"; done) $shims
tool ca65 $(cd "$O/src" && ls ca65/*.c) $(for m in $common_ca65; do echo "common/$m.c"; done) $shims shim/stat.c

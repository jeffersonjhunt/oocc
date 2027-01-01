#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# ca65, ld65 and cc65 built as OODOS 2.x programs, CA65.816, LD65.816 and CC65.816 (1.5 unit 9, oocc#22; cc65,
# oocc#2): the same sources as the host's tools, compiled by this tree's cc65 -t oodos -O (the LARGE model), assembled
# by its ca65 and linked by its ld65 with lib/oodos.cfg and lib/oodos.lib, as cl65 -t oodos links a program.
#
# A tool is more code than a bank, and the compiler splits a file's code across banks but not a program's files, so
# each file's code is placed in a segment of its own choosing, by --code-name: every module is compiled once into
# CODE for its size, then the modules are packed, largest first (by name when two are the same size), each into the
# first of CODE, CODE2 to CODE14 (oodos.cfg's code areas, LIBCODE and LIBCODE2 left to the library) with room for
# it, at most 61,440 bytes a segment (cc65's --code-bank-limit), and compiled again into it. A file the compiler
# splits itself (cc65's codeopt.c) goes in a segment with room for its first part and the ones after it, in turn,
# with room for the rest, since the compiler names them so (CODE5's code goes on in CODE6). The packing depends only
# on the sources and the compiler, so the same tree gives the same .816 files.
#
# The banner says what the host tools' says: the same version, and their BUILD_ID (or BUILD_ID from the environment).
# The default search paths (oocc#276) are the system card's library, SYSTEM:/System/Library (make oodos-library
# writes it, as oodos/Library: doc/oodos.md): include/ for cc65, asminc/ for ca65, lib/ and cfg/ for ld65, built in
# as the host's are from PREFIX (src/Makefile's OOCC_INC and the rest). They come after -I, -L and --cfg-path, and
# after OOCC_INC, OOCC_ASMINC, OOCC_LIB, OOCC_OBJ, OOCC_CFG and OOCC_HOME; the tool's own folder comes after them
# (common/searchpath.c's AddSubSearchPathFromBin).
#
# CC65.816's read-only data is outside its data bank (oocc#265): its modules are compiled with --far-rodata, which
# puts the messages, tables and string literals in the segment FARRODATA, reached by long addressing, and it is
# linked with src/oodos-tools.cfg, lib/oodos.cfg with that one memory area more. The data bank holds the rest: the
# library's read-only data, and the data and BSS. CA65.816 and LD65.816 are built as any program is.
#
# Usage: src/oodos-tools.sh [OUTDIR]      (from the tree's top, after make bin lib; OUTDIR is oodos/ by default)
# Writes OUTDIR/CA65.816, OUTDIR/LD65.816 and OUTDIR/CC65.816, each with a map (.map); the work is in wrk/oodos/.
set -e
T=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$T/oodos}
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
W=$T/wrk/oodos
for f in bin/cc65 bin/ca65 bin/ld65 lib/oodos.lib lib/oodos.cfg; do
    [ -f "$T/$f" ] || { echo "$0: no $f: build it with make bin lib" >&2; exit 2; }
done
# The host tools' BUILD_ID, from ca65's banner ("ca65 (oocc) 1.17.0 - Git abc1234"), so the two say the same
# (none, if theirs has none)
[ -n "${BUILD_ID:-}" ] || BUILD_ID=$("$T/bin/ca65" -V 2>&1 | sed -n 's/^ca65 (oocc) [0-9.]* - //p')

# The modules of src/common each tool's host link takes from common.a
common_ld65="abend addrsize alignment assertion chartype check cmdline coll consprop exprdefs fileid filetype fname
gentype hashfunc hashtab print searchpath strbuf strpool strutil target version xmalloc xsprintf"
common_cc65="abend addrsize chartype check cmdline coll cpu debugflag filestat fname fp hashfunc intstack mmodel print
searchpath segnames shift strbuf strstack strutil target tgttrans version xmalloc xsprintf"
common_ca65="abend addrsize alignment assertion bitops capability chartype check cmdline coll consprop cpu debugflag
exprdefs filestat fname gentype hashfunc hashtab intstack mmodel print searchpath segnames shift strbuf strpool
strutil target tgttrans version xmalloc xsprintf"

# The system card's library (oocc#276, above)
LIBRARY=SYSTEM:/System/Library

# cc SOURCE SEGMENT OBJECT: one module, its code in SEGMENT (with the options in $ccopts, if any)
cc() {
    s=${3%.o}.s
    (cd "$T/src" && "$T/bin/cc65" -t oodos -O $ccopts --code-name "$2" ${BUILD_ID:+-DBUILD_ID="\"$BUILD_ID\""} \
        -DOOCC_INC="\"$LIBRARY/include\"" -DOOCC_ASMINC="\"$LIBRARY/asminc\"" -DOOCC_LIB="\"$LIBRARY/lib\"" \
        -DOOCC_OBJ="\"$LIBRARY/lib\"" -DOOCC_CFG="\"$LIBRARY/cfg\"" \
        -I common -I "$(dirname "$1")" -o "$s" "$1") 2>"${3%.o}.err" || { cat "${3%.o}.err" >&2; exit 1; }
    "$T/bin/ca65" -t oodos -o "$3" "$s"
}

# farrefs DIR: oodos_tools_far_rodata_refs_long (oocc#275). A module's read-only data goes in FARRODATA when the
# module that defines it is compiled, but whether a reference to it is long is decided where it is used, so a file
# that sees a const object declared without const would read it through the data bank: the wrong bytes, with no
# error, and only on OODOS. The scan names a label in FARRODATA (its own, an alias of one, or one imported from the
# module that exports it) referenced by an instruction or a .word or .addr other than long (f:) or as an immediate
# (#^(X), #.loword(X)), and fails naming the file, its line and the label.
farrefs() {
    awk '
    FNR == 1 { seg = "" }
    { line = $0; sub(/;.*/, "", line) }
    pass == 1 {
        if (line ~ /^\.segment/) { seg = line; gsub(/^\.segment[ \t]*"|".*$/, "", seg); next }
        if (line ~ /^[ \t]*\.export[ \t]/) { e = line; sub(/^[ \t]*\.export[ \t]*/, "", e); n = split(e, x, /[ \t,]+/); for (i = 1; i <= n; i++) ex[FILENAME, x[i]] = 1; next }
        if (line ~ /^[ \t]*\.import[ \t]/) { e = line; sub(/^[ \t]*\.import[ \t]*/, "", e); n = split(e, x, /[ \t,]+/); for (i = 1; i <= n; i++) im[FILENAME SUBSEP x[i]] = x[i]; next }
        if (match(line, /^[A-Za-z_][A-Za-z0-9_]*[ \t]*:=[ \t]*[A-Za-z_][A-Za-z0-9_]*/)) {
            split(substr(line, 1, RLENGTH), x, /[ \t]*:=[ \t]*/); al[FILENAME SUBSEP x[1]] = FILENAME SUBSEP x[2]; next
        }
        if (seg == "FARRODATA" && match(line, /^[A-Za-z_][A-Za-z0-9_]*:/)) far[FILENAME SUBSEP substr(line, 1, RLENGTH - 1)] = 1
        next
    }
    !resolved {
        resolved = 1
        for (k in far) { split(k, x, SUBSEP); if (ex[x[1], x[2]]) gfar[x[2]] = 1 }
        for (k in im) if (im[k] in gfar) far[k] = 1
        do { ch = 0; for (k in al) if (!(k in far) && (al[k] in far)) { far[k] = 1; ch = 1 } } while (ch)
    }
    {
        sub(/^[A-Za-z_][A-Za-z0-9_]*:([^=]|$)/, " ", line)
        if (!match(line, /^[ \t]+([a-z][a-z][a-z]|\.word|\.addr)[ \t]+/)) next
        op = substr(line, RLENGTH + 1)
        if (op ~ /^#/) next
        gsub(/\$[0-9A-Fa-f]+/, "0", op)
        p = 0
        while (match(substr(op, p + 1), /[A-Za-z_][A-Za-z0-9_]*/)) {
            s = p + RSTART; p = s + RLENGTH - 1; n = substr(op, s, RLENGTH)
            if ((FILENAME SUBSEP n) in far && substr(op, s - 2, 2) != "f:") {
                printf "oodos_tools_far_rodata_refs_long: %s:%d: %s, in FARRODATA, referenced the short way: %s\n", FILENAME, FNR, n, $0
                bad = 1
            }
        }
    }
    END {
        if (bad) { print "oodos_tools_far_rodata_refs_long: FAILED: CC65.816 would read these through the data bank (oocc#275)"; exit 1 }
        print "oodos_tools_far_rodata_refs_long: passed"
    }' pass=1 "$1"/*.s pass=2 "$1"/*.s
}

# tool NAME MODULES...: compile, pack and link one tool into OUTDIR/NAME.816 (with the config $cfg, if set)
tool() {
    t=$1
    shift
    w=$W/$t
    rm -rf "$w"
    mkdir -p "$w"
    : >"$w/sizes.raw"
    for c in "$@"; do
        o=$w/$(echo "${c%.c}" | tr / -).o
        cc "$c" CODE "$o"
        # its total, its name, then its parts: CODE's, and CODE2's on if the compiler split it (--code-bank-limit)
        "$T/bin/od65" --dump-segsize "$o" | awk -v c="$c" '
            $1 ~ /^CODE[0-9]*:$/ { n = substr($1, 5, length($1) - 5); p[n == "" ? 1 : n] = $2; t += $2 }
            END { printf "%d %s", t, c; for (i = 1; i in p; i++) printf " %d", p[i]; printf "\n" }' >>"$w/sizes.raw"
    done
    sort -k1,1nr -k2,2 "$w/sizes.raw" >"$w/sizes.txt"
    # a split file's parts go in consecutive segments, as the compiler names them (CODE5's go on in CODE6)
    awk '{
        k = NF - 2
        for (i = 1; i + k - 1 <= 14; i++) {
            for (j = 0; j < k && u[i + j] + $(j + 3) <= 61440; j++) ;
            if (j < k) continue
            for (j = 0; j < k; j++) u[i + j] += $(j + 3)
            print (i == 1 ? "CODE" : "CODE" i), $2; next
        }
        print "no code segment has room for " $2 > "/dev/stderr"; exit 1
    }' "$w/sizes.txt" >"$w/pack.txt"
    while read -r seg c; do
        [ "$seg" = CODE ] || cc "$c" "$seg" "$w/$(echo "${c%.c}" | tr / -).o"
    done <"$w/pack.txt"
    up=$(echo "$t" | tr a-z A-Z)
    "$T/bin/ld65" -C "${cfg:-$T/lib/oodos.cfg}" ${stack:+-D __STACKSIZE__=$stack} -m "$OUT/$up.map" -o "$OUT/$up.816" \
        "$w"/*.o "$T/lib/oodos.lib"
    echo "$up.816: $(wc -c <"$OUT/$up.816") bytes; code in $(cut -d' ' -f1 "$w/pack.txt" | sort -u | tr '\n' ' ')"
}

tool ld65 $(cd "$T/src" && ls ld65/*.c) $(for m in $common_ld65; do echo "common/$m.c"; done)
tool ca65 $(cd "$T/src" && ls ca65/*.c) $(for m in $common_ca65; do echo "common/$m.c"; done)
# cc65 parses an expression by recursion, a level a precedence, and a statement by recursion too: its stack is
# OODOS's most, 16,384 bytes (lib/oodos.cfg), where ca65's and ld65's are the default 4,096. Its read-only data is
# outside its data bank (oocc#265, above).
stack=16384 ccopts=--far-rodata cfg=$T/src/oodos-tools.cfg tool cc65 $(cd "$T/src" && ls cc65/*.c) $(for m in $common_cc65; do echo "common/$m.c"; done)
# Every reference to CC65.816's moved read-only data is long (oocc#275, above)
farrefs "$W/cc65" || exit 1

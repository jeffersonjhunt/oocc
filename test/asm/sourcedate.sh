#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# SOURCE_DATE_EPOCH (oocc#106): with it set, the same sources built twice give the same bytes, though every file's
# modified time differs between the builds. A C file compiled with debug information (cc65 records its time), a
# source that includes a file and a binary (ca65 records their times, and the time it ran), an archive of the
# objects (ar65 records theirs) and a program linked from it: built, every file given later times, built again. The
# objects, the library and the program must be the same, byte for byte. The times are all after the epoch, so each
# tool records the epoch, not the file's time.
#
# Usage: test/asm/sourcedate.sh BINDIR
set -e
[ $# -eq 1 ] || { echo "usage: $0 BINDIR" >&2; exit 2; }
BIN=$(cd "$1" && pwd)
H=$(cd "$(dirname "$0")" && pwd)
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-sourcedate.XXXXXX")
trap 'rm -rf "$W"' EXIT
export SOURCE_DATE_EPOCH=1796385600   # 2026-12-04 12:00:00 UTC

cd "$W"
cat >add.c <<'EOF'
int add (int a, int b)
{
    return a + b;
}
EOF
cat >main.s <<'EOF'
        .include "main.inc"
        .import _add
        .export __oocc_model_medium : absolute = 1   ; the model's marker, which add.o imports (spec/abi-65816.md 9.1)
        .segment "CODE"
start:  jsr     _add
        rts
        .segment "RODATA"
        .incbin "data.bin"
        .byte   <.time
EOF
echo '        .p816' >main.inc
printf 'OOCC' >data.bin

# build N SECONDS: every source given the time SECONDS, each file made given it too, and the outputs kept in outN/
build() {
    touch -d "@$2" add.c main.s main.inc data.bin
    "$BIN/cc65" -g -o add.s add.c
    touch -d "@$2" add.s
    "$BIN/ca65" -g -o add.o add.s
    "$BIN/ca65" -g -o main.o main.s
    touch -d "@$2" add.o main.o
    rm -f t.lib
    "$BIN/ar65" a t.lib add.o
    "$BIN/ld65" -C "$H/asmtest.cfg" -o t.bin main.o t.lib
    mkdir "out$1"
    cp add.s add.o main.o t.lib t.bin "out$1/"
}
build 1 1796990000
build 2 1796990061

fail=0
for f in add.s add.o main.o t.lib t.bin; do
    cmp -s "out1/$f" "out2/$f" || { echo "FAIL: $f differs between the two builds"; fail=1; }
done
[ "$fail" -eq 0 ] || exit 1
echo "sourcedate: the objects, the library and the program the same in both builds"

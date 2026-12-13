#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc C6(a): ld65's .816 programs (src/ld65/o816.c; plans/c6-oodos-programs.md, part 0) against oodos's own maker,
# tools/mk816.py at util/run816/oodos.pin (python3 -I, on the host only), and cl65 -t oodos's refusals:
#
# - kinds.s, every relocation the writer makes, linked by ld65 with FORMAT o816 (kinds.cfg), and by mk816.py from
#   ld65's per-segment links (kinds-mk.cfg); FIRST.816 and RUNNER.816 (first.c, runner.c), by cl65 -t oodos and by
#   mk816.py from the same objects and lib/oodos.lib (oodos-mk.cfg, oodos.cfg's layout): each pair agrees field by
#   field (cmp816.py: the header, each segment's bytes, the relocations as a set), and mk816.py --dump reads both;
# - the stack: 256 and 16,384 bytes are the header's, 255 and 16,385 refused, by cl65 --stack-size;
# - a data segment of whole pages a byte bigger in memory;
# - an address the format can't relocate (one that moves with two segments, or doubled) refused, with its line;
# - a MEDIUM object refused (spec/abi-65816.md 9.1: __oocc_model_medium unresolved), and a 1.0 small-model one
#   (__oocc_model_small unresolved);
# - oodos's ca65 programs from the pin's test/oo2/progs (plans/o816-layouts.md): HELLO, KEYS, CLK, SPIN and BLKT by
#   mk816.py from links by prog1.cfg, and ASM from links by prog816.cfg, as oodos's test/oo2/CMakeLists.txt makes
#   them, and by ld65 with the same layouts in o816 (prog1-o816.cfg, prog816-o816.cfg): field by field the same
#   (cmp816.py), but for mk816.py's high-byte relocations against a bank-aligned segment, which ld65 leaves out, and
#   counts (cmp816.py --bank-high; plans/o816-bank-relocs.md), and ASM's RODATA segment's kind (ld65's code, 1, where
#   mk816.py's is rodata, 2; the loader treats them alike);
# - the bank-aligned programs loaded at two placements, as OODOS's loader would load them, against ld65's own links
#   at the same addresses (banks.py): those five and ASM, DATABANK.816's layout (run.sh's), kinds.s with every area
#   bank-aligned and as it is, and a program linked by cl65 -t oodos --bank-align (cfg/oodos-bank.cfg);
# - between two bank-aligned segments, a BRL and a difference refused as moving with two segments, and `.loword' of a
#   difference and of a page-aligned address plus a bank-aligned one linked, and right at two placements;
# - alignments: a config's `align = $10000' on a memory area's first segment and a source's `.align $10000' make it
#   bank-aligned (the segment entry's byte 2, 16); anything from $200 to $8000, or 3, is refused, from the config or
#   the source, and so is a bank's alignment on a segment after the first, and a segment not on its own alignment
#   (DATA's `.align $100' after 3 bytes of RODATA);
# - a whole bank of C's BSS is padded, and so refused (65,537 bytes), where BLKT's, assembly's, isn't.
#
# Usage: test/oodos/ld65.sh BINDIR
set -e
[ $# -eq 1 ] || { echo "usage: $0 BINDIR" >&2; exit 2; }
BIN=$(cd "$1" && pwd)
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../.." && pwd)
[ -f "$R/lib/oodos.lib" ] || { echo "no lib/oodos.lib: build it with make lib" >&2; exit 2; }
OODOS=$(sh "$R/ci/fetch-pin.sh" oodos)
MK=$OODOS/tools/mk816.py
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-ld65-816.XXXXXX")
pass=0
fail=0
ok() { pass=$((pass + 1)); }
bad() { echo "FAIL: $*"; fail=$((fail + 1)); }

# agree NAME A.816 B.816: the pair agrees, and mk816.py reads each
agree() {
    if python3 -I "$MK" --dump "$2" >"$W/$1.dump-a" 2>&1 && python3 -I "$MK" --dump "$3" >"$W/$1.dump-b" 2>&1 &&
        python3 -I "$H/cmp816.py" "$OODOS/tools" "$2" "$3"; then
        ok
    else
        bad "$1: ld65's .816 and mk816.py's differ"
        cat "$W/$1.dump-a" "$W/$1.dump-b"
    fi
}

# The sample of every kind
"$BIN/ca65" -o "$W/kinds.o" "$H/kinds.s"
"$BIN/ld65" -C "$H/kinds.cfg" -o "$W/kinds.816" "$W/kinds.o"
python3 -I "$MK" -o "$W/kinds-mk.816" --seg code=code --seg code2=code --seg data=data,bss=__BSS_SIZE__ \
    --entry start --dbr data --stack 0x800 \
    --link "$BIN/ld65 -C $H/kinds-mk.cfg -D B_code={code} -D B_code2={code2} -D B_data={data} $W/kinds.o -o {dir}/p -Ln {dir}/p.lbl" \
    --file '{dir}/p.{seg}' --syms '{dir}/p.lbl'
agree kinds "$W/kinds.816" "$W/kinds-mk.816"

# Two C programs with the library
for p in first runner; do
    "$BIN/cl65" -t oodos -O -c -o "$W/$p.o" "$H/$p.c"
    "$BIN/cl65" -t oodos -o "$W/$p.816" "$W/$p.o"
    python3 -I "$MK" -o "$W/$p-mk.816" --seg code=code --seg libcode=code --seg data=data,bss=__BSS_SIZE__ \
        --entry start --dbr data \
        --link "$BIN/ld65 -C $H/oodos-mk.cfg -D B_code={code} -D B_libcode={libcode} -D B_data={data} $W/$p.o $R/lib/oodos.lib -o {dir}/p -Ln {dir}/p.lbl" \
        --file '{dir}/p.{seg}' --syms '{dir}/p.lbl'
    agree "$p" "$W/$p.816" "$W/$p-mk.816"
done

# The stack: the header's at 256 and 16384 (bytes 16-17), refused outside
for s in 256 16384; do
    "$BIN/cl65" -t oodos --stack-size $s -o "$W/s.816" "$W/runner.o"
    got=$(od -An -tu2 -j16 -N2 "$W/s.816" | tr -d ' ')
    if [ "$got" = "$s" ]; then ok; else bad "--stack-size $s: the header says $got"; fi
done
for s in 255 16385; do
    if "$BIN/cl65" -t oodos --stack-size $s -o "$W/s.816" "$W/runner.o" >"$W/s.log" 2>&1; then
        bad "--stack-size $s was taken"
    elif grep -q "outside 256 to 16384" "$W/s.log"; then ok
    else bad "--stack-size $s: refused, but not for the stack: $(cat "$W/s.log")"
    fi
done

# A data segment of whole pages gets a byte more (spec/abi-65816.md 9.3: no object on a bank's last byte); one of
# 300 bytes stays as it is. Segment 1's size in memory (header 32, its entry's bytes 4-7)
for n in 256 300; do
    printf '        .setcpu "65816"\n        .export start\n        .segment "CODE"\nstart:  rtl\n        .segment "DATA"\n        .res %d, 1\n' $n >"$W/pages.s"
    "$BIN/ca65" -o "$W/pages.o" "$W/pages.s"
    "$BIN/ld65" -C "$H/kinds.cfg" -o "$W/pages.816" "$W/pages.o" 2>"$W/pages.log" || cat "$W/pages.log"
    got=$(od -An -tu4 -j52 -N4 "$W/pages.816" | tr -d ' ')
    want=$n; [ $n -ne 256 ] || want=257
    if [ "$got" = "$want" ]; then ok; else bad "a data segment of $n bytes: $got in memory, not $want"; fi
done

# Addresses the format can't relocate
printf '        .setcpu "65816"\n        .export start\n        .segment "CODE"\nstart:  rtl\n        .segment "RODATA"\nm:      .word m + start\n' >"$W/two.s"
printf '        .setcpu "65816"\n        .export start\n        .segment "CODE"\nstart:  rtl\n        .segment "RODATA"\nm:      .word m * 2\n' >"$W/twice.s"
for t in two twice; do
    "$BIN/ca65" -o "$W/$t.o" "$W/$t.s"
    if "$BIN/ld65" -C "$H/kinds.cfg" -o "$W/$t.816" "$W/$t.o" >"$W/$t.log" 2>&1; then
        bad "$t.s: linked"
    elif grep -q "can't relocate in module.*$t\.s.*, line 6" "$W/$t.log"; then ok
    else bad "$t.s: refused, but not as expected: $(cat "$W/$t.log")"
    fi
done

# A MEDIUM object, and 1.0's small-model one (the same, importing 1.0's marker)
"$BIN/cc65" -I "$R/include" -o "$W/small.s" "$H/runner.c"
"$BIN/ca65" -o "$W/small.o" "$W/small.s"
if "$BIN/ld65" -t oodos -o "$W/small.816" "$W/small.o" "$R/lib/oodos.lib" >"$W/small.log" 2>&1; then
    bad "a MEDIUM object linked for OODOS"
elif grep -q "__oocc_model_medium" "$W/small.log"; then ok
else bad "the MEDIUM object: refused, but not by its marker: $(cat "$W/small.log")"
fi
sed 's/__oocc_model_medium/__oocc_model_small/' "$W/small.s" >"$W/old.s"
"$BIN/ca65" -o "$W/old.o" "$W/old.s"
if "$BIN/ld65" -t oodos -o "$W/old.816" "$W/old.o" "$R/lib/oodos.lib" >"$W/old.log" 2>&1; then
    bad "a 1.0 small-model object linked for OODOS"
elif grep -q "__oocc_model_small" "$W/old.log"; then ok
else bad "the 1.0 small-model object: refused, but not by its marker: $(cat "$W/old.log")"
fi

# oodos's ca65 programs, both ways (oodos's test/oo2/CMakeLists.txt: oo2_asm816 and ASM.816)
PROGS=$OODOS/test/oo2/progs
for n in hello keys clk spin blkt; do
    "$BIN/ca65" --cpu 65816 -g -I "$OODOS/oodos2/include" -I "$PROGS" "$PROGS/$n.s" -o "$W/$n.o"
    buf=16711680
    set -- --seg prog=code,bss=__BSS_SIZE__,align=bank
    if [ $n = blkt ]; then
        set -- "$@" --seg buf=bss,bss=65536,align=bank
        buf="{buf}"
    fi
    python3 -I "$MK" -o "$W/$n-mk.816" "$@" --entry start --dbr prog \
        --link "$BIN/ld65 -C $PROGS/prog1.cfg -D B_prog={prog} -D B_buf=$buf $W/$n.o -o {dir}/p -Ln {dir}/p.lbl" \
        --file '{dir}/p.{seg}' --syms '{dir}/p.lbl' >"$W/$n-mk.log" 2>&1 || cat "$W/$n-mk.log"
    if "$BIN/ld65" -C "$H/prog1-o816.cfg" -o "$W/$n.816" "$W/$n.o" >"$W/$n.log" 2>&1 &&
        python3 -I "$H/cmp816.py" --bank-high "$OODOS/tools" "$W/$n.816" "$W/$n-mk.816"; then
        ok
    else
        bad "$n: ld65's .816 isn't mk816.py's: $(cat "$W/$n.log")"
    fi
done
"$BIN/ca65" --cpu 65816 -g -I "$OODOS/oodos2/include" "$PROGS/asm816.s" -o "$W/asm816.o"
python3 -I "$MK" -o "$W/asm-mk.816" --seg code=code --seg code2=code,align=bank --seg rodata=rodata \
    --seg data=data,align=bank,bss=__BSS_SIZE__ --entry start --dbr data \
    --link "$BIN/ld65 -C $PROGS/prog816.cfg -D B_code={code} -D B_code2={code2} -D B_rodata={rodata} -D B_data={data} $W/asm816.o -o {dir}/p -Ln {dir}/p.lbl" \
    --file '{dir}/p.{seg}' --syms '{dir}/p.lbl' >"$W/asm-mk.log" 2>&1 || cat "$W/asm-mk.log"
if "$BIN/ld65" -C "$H/prog816-o816.cfg" -o "$W/asm.816" "$W/asm816.o" >"$W/asm.log" 2>&1 &&
    python3 -I "$H/cmp816.py" --bank-high --rodata-code "$OODOS/tools" "$W/asm.816" "$W/asm-mk.816"; then
    ok
else
    bad "asm816: ld65's .816 isn't mk816.py's but for RODATA's kind: $(cat "$W/asm.log")"
fi

# The bank-aligned programs at two placements (banks.py): banks NAME CONFIG FILE.816 OBJECT...
banks() {
    n=$1 cfg=$2 f=$3
    shift 3
    mkdir -p "$W/banks-$n"
    if python3 -I "$H/banks.py" "$BIN/ld65" "$cfg" "$f" "$W/banks-$n" "$@"; then ok; else bad "$n: not as linked at two placements"; fi
}
for n in hello keys clk spin blkt; do
    banks "$n" "$H/prog1-o816.cfg" "$W/$n.816" "$W/$n.o"
done
banks asm "$H/prog816-o816.cfg" "$W/asm.816" "$W/asm816.o"
sed 's/^\(    CODE:   load = CODE,  type = ro\);/\1, align = $10000;/
     s/^\(    CODE2:  load = CODE2, type = ro\);/\1, align = $10000;/
     s/^\(    RODATA: load = DATA,  type = ro\);/\1, align = $10000;/' "$H/kinds.cfg" >"$W/kinds-bank.cfg"
[ "$(grep -c 'align = \$10000;$' "$W/kinds-bank.cfg")" -eq 3 ] || bad "kinds.cfg's CODE, CODE2 or RODATA line changed"
"$BIN/ld65" -C "$W/kinds-bank.cfg" -o "$W/kinds-bank.816" "$W/kinds.o"
banks kinds-bank "$W/kinds-bank.cfg" "$W/kinds-bank.816" "$W/kinds.o"
banks kinds "$H/kinds.cfg" "$W/kinds.816" "$W/kinds.o"
sed 's/^\(    RODATA: *load = DATA, *type = ro, define = yes\);$/\1, align = $10000;/' "$R/lib/oodos.cfg" >"$W/databank.cfg"
grep -q 'RODATA:.*align = \$10000;$' "$W/databank.cfg" || bad "oodos.cfg's RODATA line changed"
"$BIN/cl65" -t oodos -O -c -o "$W/databank.o" "$H/databank.c"
"$BIN/cl65" -t oodos -C "$W/databank.cfg" -o "$W/databank.816" "$W/databank.o"
banks databank "$W/databank.cfg" "$W/databank.816" "$W/databank.o" "$R/lib/oodos.lib"
"$BIN/cl65" -t oodos --bank-align -o "$W/first-bank.816" "$W/first.o"
banks first-bank "$R/lib/oodos-bank.cfg" "$W/first-bank.816" "$W/first.o" "$R/lib/oodos.lib"

# Between two bank-aligned segments (CODE and CODE2 here): a relative branch, and a difference, change with either
# only above the field, and are refused as moving with two segments (the review's R0R-1), where `.loword' of a
# difference is constant, and `.loword' of a page-aligned address plus a bank-aligned one moves with the first alone
sed 's/^\(    CODE:   load = CODE,  type = ro\);/\1, align = $10000;/
     s/^\(    CODE2:  load = CODE2, type = ro\);/\1, align = $10000;/' "$H/kinds.cfg" >"$W/codes.cfg"
[ "$(grep -c 'align = \$10000;$' "$W/codes.cfg")" -eq 2 ] || bad "kinds.cfg's CODE or CODE2 line changed"
printf '        .setcpu "65816"\n        .export start\n        .segment "CODE"\nstart:  brl     far\n        rtl\n        .segment "CODE2"\n        nop\nfar:    rtl\n        .segment "DATA"\n        .byte   1\n' >"$W/brl.s"
printf '        .setcpu "65816"\n        .export start\n        .segment "CODE"\nstart:  rtl\n        .segment "RODATA"\n        .word   far - start\n        .segment "CODE2"\nfar:    rtl\n' >"$W/diff.s"
for t in 'brl 4' 'diff 6'; do
    set -- $t
    t=$1
    "$BIN/ca65" -o "$W/$t.o" "$W/$t.s"
    if "$BIN/ld65" -C "$W/codes.cfg" -o "$W/$t.816" "$W/$t.o" >"$W/$t.log" 2>&1; then
        bad "$t.s, between two bank-aligned segments: linked"
    elif grep -q "can't relocate in module.*$t\.s.*, line $2: it moves with the addresses of two segments, CODE and CODE2" "$W/$t.log"
    then ok
    else bad "$t.s: refused, but not as expected: $(cat "$W/$t.log")"
    fi
done
printf '        .setcpu "65816"\n        .export start\n        .segment "CODE"\nstart:  rtl\n        .segment "RODATA"\n        .word   .loword(far - start)\n        .word   .loword(var + far)\n        .segment "CODE2"\n        nop\nfar:    rtl\n        .segment "DATA"\n        .byte   1\nvar:    .byte   2\n' >"$W/loword.s"
"$BIN/ca65" -o "$W/loword.o" "$W/loword.s"
if "$BIN/ld65" -C "$W/codes.cfg" -o "$W/loword.816" "$W/loword.o" >"$W/loword.log" 2>&1; then
    banks loword "$W/codes.cfg" "$W/loword.816" "$W/loword.o"
else
    bad "loword.s: refused: $(cat "$W/loword.log")"
fi

# Alignments. align1 CFGALIGN SRCALIGN: code at the area's start, data in DATA with the alignments given; the
# config's line is kinds.cfg's DATA. Segment 1's alignment byte: header 32, its entry's byte 2
align1() {
    printf '        .setcpu "65816"\n        .export start\n        .segment "CODE"\nstart:  rtl\n        .segment "DATA"\n        .align %s\n        .byte 1\n' "$2" >"$W/al.s"
    sed "s/^    DATA:   load = DATA,  type = rw;/    DATA:   load = DATA,  type = rw, align = $1;/" "$H/kinds.cfg" >"$W/al.cfg"
    grep -q "type = rw, align = $1;" "$W/al.cfg" || { bad "kinds.cfg's DATA line changed"; return 1; }
    "$BIN/ca65" -o "$W/al.o" "$W/al.s" && "$BIN/ld65" -C "$W/al.cfg" -o "$W/al.816" "$W/al.o" >"$W/al.log" 2>&1
}
# bank-aligned, by the config and by the source, with DATA first in its area (no RODATA)
for a in '$10000 1' '1 $10000'; do
    set -- $a
    if align1 "$1" "$2"; then
        got=$(od -An -tu1 -j50 -N1 "$W/al.816" | tr -d ' ')
        if [ "$got" = 16 ]; then ok; else bad "align $1, .align $2: segment 1's alignment is $got, not a bank's (16)"; fi
    else
        bad "align $1, .align $2: refused: $(cat "$W/al.log")"
    fi
done
# refused: $1000 from the config or the source
for a in '$1000 1' '1 $1000' '$200 1' '$8000 1' '3 1' '1 3'; do
    set -- $a
    if align1 "$1" "$2"; then
        bad "align $1, .align $2: linked"
    elif grep -q "is aligned to \$[0-9A-F]*: the loader keeps a page's alignment at most" "$W/al.log"; then ok
    else bad "align $1, .align $2: refused, but not for its alignment: $(cat "$W/al.log")"
    fi
done
# refused: a bank's alignment on a segment after the first (DATA's, after RODATA)
printf '        .setcpu "65816"\n        .export start\n        .segment "CODE"\nstart:  rtl\n        .segment "RODATA"\n        .byte 2\n        .segment "DATA"\n        .align $10000\n        .byte 1\n' >"$W/al2.s"
"$BIN/ca65" -o "$W/al2.o" "$W/al2.s"
if "$BIN/ld65" -C "$H/kinds.cfg" -o "$W/al2.816" "$W/al2.o" >"$W/al2.log" 2>&1; then
    bad "a bank's alignment after RODATA: linked"
elif grep -q "the loader keeps a bank's alignment only at a memory area's start" "$W/al2.log"; then ok
else bad "a bank's alignment after RODATA: refused, but not for its alignment: $(cat "$W/al2.log")"
fi
# refused: a segment not on its own alignment (DATA's .align $100, 3 bytes into its area)
printf '        .setcpu "65816"\n        .export start\n        .segment "CODE"\nstart:  rtl\n        .segment "RODATA"\n        .byte 1, 2, 3\n        .segment "DATA"\n        .align $100\n        .byte 1\n' >"$W/al3.s"
"$BIN/ca65" -o "$W/al3.o" "$W/al3.s"
if "$BIN/ld65" -C "$H/kinds.cfg" -o "$W/al3.816" "$W/al3.o" >"$W/al3.log" 2>&1; then
    bad "DATA's .align \$100 after 3 bytes of RODATA: linked"
elif grep -q "is aligned to \$100, but starts \$3 bytes into memory area .DATA., not on its alignment" "$W/al3.log"
then ok
else bad "DATA's .align \$100 after 3 bytes of RODATA: refused, but not for its alignment: $(cat "$W/al3.log")"
fi

# A whole bank of C's BSS (the review's L1): its last object's end would wrap, so it gets the pad and is refused
sed 's/^\(    LIBCODE2: start = $070000, size = $10000, type = ro, file = %O;\)$/\1\n    BIG:     start = $080000, size = $10000, type = rw, file = %O;/
     s/^\(    BSS: *load = DATA, *type = bss, define = yes;\)$/\1\n    BIGBSS:  load = BIG,     type = bss;/' "$R/lib/oodos.cfg" >"$W/big.cfg"
[ "$(grep -c 'BIG' "$W/big.cfg")" -eq 2 ] || bad "oodos.cfg's LIBCODE2 or BSS line changed"
printf '#pragma bss-name (push,"BIGBSS")\nchar a[32768];\nchar b[32768];\n#pragma bss-name (pop)\nint main (void) { return a[0] + b[32767]; }\n' >"$W/big.c"
if "$BIN/cl65" -t oodos -C "$W/big.cfg" -o "$W/big.816" "$W/big.c" >"$W/big.log" 2>&1; then
    bad "a whole bank of C's BSS: linked"
elif grep -q "Memory area .BIG. holds 65537 bytes" "$W/big.log"; then ok
else bad "a whole bank of C's BSS: refused, but not by its size: $(cat "$W/big.log")"
fi

rm -rf "$W"
echo "OODOS .816 by ld65: $pass passed, $fail failed"
[ "$fail" -eq 0 ]

#!/bin/sh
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
# - an object of the small data model refused (spec/abi-65816.md 9.1: __oocc_model_small unresolved).
#
# Usage: test/oodos/ld65.sh BINDIR
set -e
[ $# -eq 1 ] || { echo "usage: $0 BINDIR" >&2; exit 2; }
BIN=$(cd "$1" && pwd)
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../.." && pwd)
[ -f "$R/lib/oodos.lib" ] || { echo "no lib/oodos.lib: build it with make -C libsrc native816" >&2; exit 2; }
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

# The small model's object
"$BIN/cc65" --native816 -I "$R/include/native816" -o "$W/small.s" "$H/runner.c"
"$BIN/ca65" -o "$W/small.o" "$W/small.s"
if "$BIN/ld65" -t oodos -o "$W/small.816" "$W/small.o" "$R/lib/oodos.lib" >"$W/small.log" 2>&1; then
    bad "a small-model object linked for OODOS"
elif grep -q "__oocc_model_small" "$W/small.log"; then ok
else bad "the small-model object: refused, but not by the model guard: $(cat "$W/small.log")"
fi

rm -rf "$W"
echo "OODOS .816 by ld65: $pass passed, $fail failed"
[ "$fail" -eq 0 ]

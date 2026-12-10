# Upstream fixes: oodos's ask 6, the wrapped constant index, `strnlen_s` — plan

The owner's go: on 2026-12-07 the owner said "yes, add it after step 3", then "as recommended" to folding oodos's
ask 6 into this unit. This unit follows step 3 (merged 73614d9d1) and comes before the lean start. Tier
`undeployed`, class `behaviour`. One branch (`fix/upstream-three`), both gates (x86-64 on the build host), one adversarial
review. oodos moves its pin (its DS2c) once this unit merges.

Three upstream bugs are open in oocc's native build. Each is fixed natively. The 6502 targets keep upstream's
behaviour until a review after oocc 1.0 ships (the owner, 2026-12-07: "Let's review it when we are stable, after we
ship 1.0 of the OOCC"). The goal for 1.0 is no known bugs in the native compiler. UPSTREAM-BUGS.md says which side
is right.

## 1. oodos's ask 6: a nested `?:` loses the inner result's high word

```c
long fl(int c, int o) { return c ? 0 : o ? lp : lq; }   /* fl(0, 1) gives lp with a wrong high word */
char *fp(int c, int o) { return c ? 0 : o ? pp : pq; }  /* the same for a large-model pointer */
```

- Reproduced at main 6be653868 and 73614d9d1 in both models, plain and `-O`. The repro is in
  /tmp/claude-1000/s/128337959258/scratchpad/ask6/t.c, and it exits 1.
- The inner `?:`'s true branch jumps to a label that the outer `?:` put on its own true branch's conversion of `0` to
  the result type. So the inner value, which is already wide, is converted a second time from its low word. That is
  `ldx #0 / cmp #$8000 …` natively, and `jsr axlong` on the 6502.
- The 6502 back end does the same, so the bug is upstream's. It sits in `hieQuest` (expr.c), the same code as the
  C3(d) entry in UPSTREAM-BUGS.md. oocc's native fix for that entry (`MoveTrueCvt`) doesn't cover this shape.
- **The fix, natively:** a label that ends a nested `?:` must never land on the outer conversion. The conversion of a
  branch applies to that branch alone.
- **Checks:** long, pointer (large model) and `unsigned long` results; nesting in the true arm, the false arm, both,
  and three deep; a constant and a variable in each arm. All run in both models, plain and `-O`. Each check is seen
  to fail against today's compiler.

## 2. A wrapped constant index folded past the operand's range

- **`unsigned` form** (UPSTREAM-BUGS.md, 2026-12-05): `(a0 + 4)[(0u & 3) - 2]` compiles to `lda a:_a0+65538`.
- **`unsigned long` form** (added by step 3): `(a + 4)[1UL - 2]` compiles to `lda a:_a+8589934598`.
- ca65 refuses both. The differential suite hits them on a few seeds in every long run. Those seeds have had to be
  checked by hand, because the failure occurs both with and without `-O`.
- **The fix, natively (question 1):** fold a constant index into the operand modulo 2^16, as the run-time index path
  already does (spec 9.4 and 9.5: an index into a static object is scaled in 16 bits). The operand then stays within
  ca65's range, and a constant index gives the same element a variable one would.
- **Checks:**
  - the UPSTREAM-BUGS repros and seeds 741379, 771389, 775437, 771482 and 773846 build and agree with gcc, where gcc
    is defined;
  - a constant index compared against the same index held in a variable, for char, int, long and struct elements,
    in both models.

## 3. `strnlen_s` is declared but not defined

- PDCLib's `string.h` declares `strnlen_s` (Annex K), but PDCLib has no definition, neither at oocc's import
  38b588d nor at its master.
- **The fix:** add `functions/string/strnlen_s.c` to oocc's PDCLib, following C11 K.3.7.4.4:
  - `strnlen_s(NULL, n)` gives 0;
  - with no null among the first `maxsize` characters it gives `maxsize`;
  - otherwise it gives the length.

  The fix is recorded in `libsrc/native816/pdclib/README-oocc.md` under "Bugs fixed".
- It joins the freestanding library only if it imports nothing outside it, and the link check decides that.
- **Checks:** the three cases above, in both models.

## The differential suite

When this unit is done, diff.sh stops calling these failures known (its header's note about seeds outside the
default range), and a build failure in either mode is a failure (question 2).

## Not this unit

- Step 3's follow-ups: F3 (a dead `pha; pla` in signed loop compares) and F4 (DeadScratch's `n816_*` reads).
- Reporting these bugs to upstream cc65 or PDCLib.

## Questions for the owner

1. **The index fold's meaning.** The programs are undefined in C: an index of 65,534 or 4,294,967,295 is past the
   array.
   - **Recommended:** fold modulo 2^16 natively. That matches what a variable index does in both models, so a
     constant and a variable give the same element.
   - The alternative is a compile-time error. The differential generator writes these indexes on purpose, as −1 and
     −2, so an error would take its programs out of the suite.
2. **The differential suite afterwards.** **Recommended:** once these are fixed, a program that doesn't build is a
   failure in every run, with no "known bug" exception. Any new front-end fault then shows up in the gate.

Say "as recommended", or answer by number. The answers are recorded below, verbatim, before any code.

## The owner's answers (2026-12-07)

The owner first asked what "the 6502 output stays as upstream has it" means. They were told: shared front-end fixes
are made for the native back end only, so oocc's 6502 targets keep upstream's bugs, and every gate proves the 6502
output unchanged. The owner deferred that question to a review after oocc 1.0 ("Let's review it when we are stable,
after we ship 1.0 of the OOCC"). Then:

"as recommended"

1. A constant index is folded modulo 2^16 natively, as a variable index already is.
2. Afterwards, a program that doesn't build is a failure in every differential run, with no "known bug" exception.

## The owner's answer on the long program (2026-12-07)

The long differential's first run (small model, seeds 780001-785000, 5000 default and 5000 promote programs) had
one failure: promote seed 782277 was still running at diff.sh's limit of 200,000,000 cycles, with -O and without.
It isn't hung. With no limit it runs 473,383,956 cycles plain and 466,942,646 with -O, and both builds agree (exit
30, checksum 69339a1e). main's compiler is the same, in both models. The recommendation was to raise diff.sh's limit
rather than bound the generator, which would change every seed's program. The owner:

"as recommended"

So:

- diff.sh's cycle limit goes from 200,000,000 to 1,000,000,000. Seed 782277 then agrees in both models. The
  default range's time doesn't change much: 18 s before, 19 s after, on the arm64 machine.
- A program that is truly hung still fails at the new limit: run816 exits 254 at 1,000,000,000 cycles (about 11 s
  for a `for (;;)` loop), and diff.sh counts any exit from 128 up as a failure.

## Progress

- Done: the three fixes (`MoveTrueCvt` with `CS_PoolLabels`; `WrapAddrOffs`; `strnlen_s.c`, in the freestanding
  library too), their checks (`test/oocc/c/questnest.c`, `wrapidx.c`, `strnlens.c`, `free/free.c`), UPSTREAM-BUGS.md,
  and diff.sh's header. The 6502's output is byte-identical to main's over test/val, ref, misc, oocc/c and
  oocc/large, plain and -O. Natively, only the two new tests' output changes over those and `free/free.c`.
- A judgement call in `WrapAddrOffs`, natively: `ca + 4 - 0xFFFEu`, with `ca` a static array, used to link as
  `_ca-65530` (ld65 took it). It now gives `_ca+6`, the element a variable index reaches. This is undefined C, and
  no existing test's output changes. The same form on a local, or with an `unsigned long`, didn't build before.
- The past-the-end rule, also a judgement call: a static's or a literal's offset that wraps is taken from 0 to
  $FFFF. Where that is past the object's end it is taken less $10000, so that it stays near the object and links:
  with `char a[8]`, `(a + 4)[0xFFFFFFF0UL]` gives `_a-12`, not `_a+65524`. Such an offset is undefined C too. An
  offset that didn't wrap is left as upstream has it (`a[0xFFFFu]` is still `_a+65535`). One within the object is always
  the positive one, which keeps objects over 32 KB right. A local's or a register variable's offset that wraps is
  taken from -$8000 to $7FFF.

## The owner's answers on the review (2026-12-07)

The adversarial review of dcf35f729 found three things; its probes and fuzzer are in
/tmp/claude-1000/s/128337959258/scratchpad/rv/ (t/w1.c-w4.c, t/q1.c, qgen.py, qone.sh). The owner's goal for 1.0
is no known bugs in the native compiler. The owner:

"as recommended"

- **F1 (large model): the bank of a wrapped constant index's address.** `&(ka + 4)[0xFFFFFFF0UL]` folds to a
  negative offset, and its bank was taken from `^(_ka-12)`: $01FFF4 where the variable index gives $02FFF4, when
  `ka` is at the start of the data bank. Fixed natively: the bank of a static's address with a constant offset is
  taken from the symbol alone, `^(sym)`. Objects never cross a bank (spec 9.3), so defined C is unchanged. Checked
  by wrapidx.c in the large model: a negative wrapped address on an object at the start of the data bank, and an
  incomplete `extern` array. UPSTREAM-BUGS.md's claim is narrowed if it needs to be.
- **F2 (small model): a past-the-end offset that didn't wrap.** `&ca[0xFFFFu]` and `&(ca + 1)[0xFFFEu]`, with
  `static char ca[8]`, gave `lda #_ca+65535`, which ld65 refuses ("Range error"). Fixed natively: the past-the-end
  rule applies to an offset in range too. From $8000 and past the object's end, it is taken less $10000. Only
  past-the-end offsets, undefined C, change. Checked by wrapidx.c in both models against the variable form.
- **F3: a struct-valued `?:` over 4 bytes crashes the compiler.** `struct s { long x; int y; } s1, s2, t;
  void f(int c) { t = c ? s1 : s2; }` gives "Internal compiler error: Unknown address type: 0420", natively and on
  the 6502 (main the same). Fixed natively, if the fix is a contained change in expr.c; else reported to the owner
  first. Checked in test/oocc/c, both models, plain and -O: struct sizes 3, 5, 6 and 8 and one with an array member,
  the result as an assignment's source, an argument, a return value, and `(c ? s1 : s2).y`. A row in
  UPSTREAM-BUGS.md: the 6502 still crashes.
- The review's fixes (2026-12-07):
  - F3: `hieQuest` loads a struct operand that no basic type replaces (3 bytes, or more than 4) by its address,
    and the `?:` is the struct referenced in the primary, an rvalue (`IsStructByAddr`, expr.c only). Such a
    struct isn't passed or returned by value at all (cc65 refuses it, and natively more than 4 bytes), so
    `structq.c` checks arguments and returns through members.
  - F1 needed more than a change in codegen: `(char *) ((long) sbuf + 0x10000L)` folds to the same `sbuf+65536`
    as pointer arithmetic would, and farptr.c 15 wants its 24-bit sum. So the fold marks an address whose offset
    pointer arithmetic put outside its object (`E_OBJ_BANK`, cleared by an integer fold), and only that takes its
    bank from `^sym`.
  - F2: such an address, as an immediate word, is `.loword`'s, which also links an offset below 0 that ld65
    refused (`&kb[0x8000u]` gives `_kb-32768`).
  - Native output changes over the corpus: the new tests, and `ref/yacc.c`'s `&yyv[-1]` (`.loword(_yyv-2)` small,
    `^(_yyv)` large), undefined C, the same address.
  - Left as it is: `(long) &ka[k] + n` with `&ka[k]` outside the object. The integer fold clears the mark, so
    the bank is the sum's. Undefined C on undefined C.

## The owner's answers on the second review (2026-12-07)

The second review of d5d4f9182 found four things. Its probes are in /tmp/claude-1000/s/128337959258/scratchpad/rv3/
(p/nbmin.c, p/nb.c, p/s24.c, sgen.py, qone.sh, run1.sh). The owner:

"as recommended"

- **N1 (critical, a regression from main):** in the large model, a pointer made from an integer that leaves its
  object's bank, then stepped by a constant, was folded as an offset into the object and given the object's bank.
  `(char *) ((long) sbuf + 0x10000L) - 1` gave `^(_sbuf)` ($020B67) where main and the variable form give $030B67.
  The +1, `[-1]` and +0x8000 forms were wrong too, and so was a static initialiser. The cause was F1's fix and
  1286147f4. Fixed in this unit: an address whose offset came from an integer fold is marked, and a later pointer
  step on it is left as upstream has it, the 24-bit sum. Checked in test/oocc/large/farptr.c, next to its check 15.
- **N2 (from F2, undefined C):** in the large model, with `kb` first in RODATA, `static const unsigned char *s1 =
  &kb[0xFFFFu];` emitted `.faraddr _kb-1` ($01FFFF) where the run-time form gives $02FFFF. Fixed in this unit:
  the folded initialiser equals the run-time form. Checked in wrapidx.c (large).
- **N3 (from F3):** `t = c ? arr[i--] : arr[i++]` with a struct over 4 bytes was refused, "Unsupported deferred
  operand size: 6": DoDeferred sized the save from the struct, but the primary holds its address. Fixed in this
  unit; checked in structq.c, both models.
- **N4 (recorded only):** two upstream bugs, on the 6502 too, open natively. (a) A byte member of a 2- or 4-byte
  struct rvalue (a `?:` or a function's result) is read as 16 bits, its high byte not cleared. (b) `(c ? s1 :
  s2).y = 5` and `.y++` are accepted for a 6-byte struct, and store through the stack slot. A row in
  UPSTREAM-BUGS.md; fixed as a unit of its own straight after this one merges, before the lean start.

Only N1's, N2's and N3's fixes get a narrow review. Three of the four findings descend from the last round's fixes
(N1 from F1 and 1286147f4, N2 from F2, N3 from F3), which is why the scope stops widening here.
- The second review's fixes (2026-12-07):
  - N3: a `?:` operand loaded by its address gives `DoDeferred` a data pointer's type for the save
    (`DoDeferredArm`). structq.c 19-22; `pd6` and `pd8` stopped the compiler before.
  - N1: an integer's constant fold marks an object's address `E_INT_OFFS` (`IntOffs`, where `E_OBJ_BANK` is
    cleared). In the large model `WrapAddrOffs` leaves a later pointer step on it as upstream does, the 24-bit sum,
    `^(sym+offs)`, with no wrap, no past-the-end rewrite and no `E_OBJ_BANK`. That is what the step reaches at run
    time while it stays in the address's bank; a step that crosses the bank is undefined C (no object crosses one).
    The small model wraps as before: its pointer is 16 bits, so the wrap is the integer's conversion to it.
    farptr.c 41: +1, -1, `[-1]`, +0x8000 and a static initialiser, each failed against d5d4f9182 alone; farptr.c's
    and statidx.c's output is now main's, byte for byte.
  - N2: an initialiser's `E_OBJ_BANK` address is `CF_OBJBANK`'s (initdata.c's `AddrType`), and `g_defdata` gives it
    in the large model as `.word .loword(sym+offs)` / `.byte ^(sym)` / `.byte $00`, as `n816_getimmed` loads it.
    wrapidx.c 27 (large). It changes the text of the yacc tests' initialisers too, large model: `_yycrank-2` and
    `_yycrank+510` (below and past the array, undefined C) now take `yycrank`'s bank, the same address unless the
    array starts its bank or ends within 92 bytes of its bank's end (G2).
  - Verified: natively, against d5d4f9182 over test/val, ref, misc, oocc/c, oocc/large and free.c (1860 compiles,
    both models, plain and -O), only structq.c, wrapidx.c (large), farptr.c and the yacc tests' initialisers
    (above) change; the 6502's output is identical (928 compiles). The review's struct fuzzer on fresh seeds:
    930002-931500 and, with `arr[n++ & 1]` and `arr[n-- & 1]` operands added, 931501-933000, all agree in both
    models, plain and -O. The long differential: small 803001-805000, large 805001-807000, 2000 + 1000 promote
    each, all agree.

## The owner's answers on the third review (2026-12-07)

The narrow review of N1-N3 (21b68c37d) found no wrong code in defined C, and two things. The owner:

"as recommended"

- **G1 (low, contrived, revision-of N1): documented, not fixed.** In the large model, after an integer fold on an
  address (even `+ 0`), a constant step that leaves the bank is folded to the 24-bit sum and carries, where the
  run-time step wraps. Absolute constants already did (`(char *) 0x03FFF0L + 0x20`, on main too). No object crosses
  a bank, so it is undefined C. Spec 9.5 now says a constant step folded onto a constant address carries, and
  farptr.c 41 notes that it relies on `sbuf` below $8000. A fix would be a fourth round of fixes to fixes.
- **G2 (text): the yacc note above** now also names an array ending within 92 bytes of its bank's end.
- Then the merge. Text only since the gates at 21b68c37d (the spec, a test comment, this plan).

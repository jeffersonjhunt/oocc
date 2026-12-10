# A `?:` as a store's address, array members of struct rvalues, and the rest of N4's review (H1-H6) — plan

The owner's go: "as recommended" on 2026-12-07 to the struct-rvalue review. That unit merged (884e97770). H1-H6
are a unit of their own, before the lean start. Tier `undeployed`, class `behaviour`. One branch
(`fix/rvalue-addr`), both gates (x86-64 on the build host), one adversarial review.

All of them except H5 are upstream bugs, also on the 6502. They are fixed natively. The 6502 targets keep upstream's
behaviour until the review after oocc 1.0. The goal for 1.0 is no known bugs in the native compiler.

## H1 (high): a `?:` used only as an address is never loaded

```c
*(one ? &a : &b) = 5;            /* stores through one's value: gcc 5 0, oocc 0 0 */
(one ? &s1 : &s2)->y = 9;
(one ? pa : pb)[1] = 7;
++*(one ? &a : &b);
```

- An expression statement is parsed with `E_NEED_NONE`, because its value is thrown away (stmt.c:742). The flag
  is passed down through `*`, `->`, `[]`, `.`, `++`/`--` and an assignment's left side, until it reaches the
  `?:`. hieQuest then doesn't load the arms. But the operator above the `?:` still uses the `?:`'s value as an
  address.
- `for`'s first and third clauses are parsed the same way (stmt.c:568 and 598), so
  `for (...; ...; *(c ? &a : &b) += 1)` has the bug too.
- Used as a value, it's right: `r = (*(c ? &b : &a) = 5)`.
- **The fix, natively (question 1):** a `?:` loads its arms unless it is the whole expression: an expression
  statement or a `for` clause. Any operator above it means its value is used.
- **The search:** besides hieQuest, check every other place that looks at `E_NEED_NONE`, to see whether it can
  drop a value an outer operator uses: `&&`, `||` and the comma.
- **Checks:** each form above, in a statement, a `for` clause, nested inside another `?:`, and with a struct
  rvalue (`*(one ? s1 : s2).p = 2`, `(one ? s1 : s2).self->y = 3`). Both models, plain and `-O`, against gcc. Each
  is seen to fail on main.

## H2 (high): an array member of a small struct rvalue

```c
struct a4 { unsigned char arr[4]; } A = {{1,2,3,4}}, B;
(one ? A : B).arr[2]             /* gcc 3, oocc 0 (small) or 29 (large) */
union { unsigned long l; unsigned char b[4]; } mk(unsigned long);
mk(0x11223344UL).b[0]            /* gcc 0x44, oocc 0 */
```

- A 1-, 2- or 4-byte struct or union is carried in A/X. An array member of one is indexed as if that value were
  an address.
- **The fix, natively:** an array member of a carried struct puts the struct in a temporary on the stack. Its
  address is then the base, as for any other array.
  - In the large model the stack is in bank 0, so that base needs bank 0, not the data bank: spec 9.3's rule for
    the address of a local.
  - The temporary lives until the end of the full expression.
- **Checks:** a `char[4]` and an `int[2]` member, from a `?:` and from a call, indexed by a constant and by a
  variable, read and passed as a pointer to a function that reads it. Both models, plain and `-O`, against gcc.

## H3 (medium): a `long` bit-field past byte 0 of a 4-byte struct stops the compiler

- `struct s { unsigned char c; unsigned long f : 21; }` is 4 bytes. `(one ? A : B).f` fails the check
  `Field.V.Offs + FieldSize <= StructSize`: offset 1 plus a 4-byte `long` is past 4.
- **The fix:** for a bit-field, the check compares its bits, `BitOffs + Width <= StructSize * 8`, and not the size
  of its declared type. The extraction is checked so it reads only bytes inside the struct.
- **Checks:** that struct, and 20-bit and 31-bit `long` fields at byte offsets 1 and 2, against gcc.

## H4 (low): `(c ? s1 : s2) = t` crashes after its error

- **The fix:** after the "Assignment to rvalue" error, the struct copy is skipped, as the `&` path now does.
- **Check:** in `test/oocc/err`, with one error and no internal error.

## H5 (low, from N4): `sizeof` of a bit-field from a struct rvalue

- **The fix:** `sizeof((one ? B : C).bf)` is refused again ("Cannot apply sizeof to bit-field"). `sizeof` checks
  the member's declared type before the conversion.
- **Check:** in `test/oocc/err`.

## H6 (low): `&` of an array member of a struct rvalue, and a plain comma as an lvalue

- **The fix:** `&(c ? s1 : s2).arr` and `&(x, s1).arr` are refused, as the owner's answer 2 on N4 already says for
  `&` of such a member. `(c, x) = 5`, `(c, x)++` and `&(c, x)` are refused too: a comma's result is never an lvalue
  (C 6.5.17).
- **Check:** `test/oocc/err` cases, with must-compile counterparts that read the same expressions.

## For oodos (through the owner, now)

The pin abff4c2a2, and every oocc before it, has H1 and H2. Until this unit merges, code built with oocc should
avoid:

- a `?:` as a store's address in a statement of its own (`*(c ? &a : &b) = x;`, `(c ? p : q)->m = x;`);
- indexing an array member of a 1-, 2- or 4-byte struct or union that a function or a `?:` returned.

vbcc builds aren't affected.

## Questions for the owner

1. **How far H1's fix reaches.**
   - **Recommended:** a `?:` loads its arms unless it is the whole of an expression statement or a `for` clause.
     That is simple and certain: anything that uses its value gets a loaded value. The only cost is in rare forms
     like `(c ? a : b), x;`, which are dead code anyway.
   - The alternative is to set "value needed" at each operator that takes an address. That's slightly smaller code
     in those rare forms, but it needs one change at each of six places, and one missed is the same bug.

Say "as recommended", or answer by number. The answers are recorded below, verbatim, before any code.

## The owner's answers (2026-12-07)

"as recommended"

1. A `?:` loads its arms unless it is the whole of an expression statement or of a `for` clause.

## Progress

- **H1, done (3a42aac43).** Natively, `hieQuest` parses its operand (everything below `?:`: `*`, `->`, `[]`, `++`,
  `--`, a cast, a parenthesised `?:`) as a value, and gives back what was asked of it after. So a `?:` leaves its arms
  unloaded only where its value is thrown away: the whole of an expression statement or a `for` clause, as answer 1
  says, and also an arm of such a `?:` and a top-level comma's operand, which are thrown away too. The cost is in
  forms like `(void)(c ? a++ : b++);`, whose arms are now loaded (a cast is an operator); none is in the corpus
  below. Checked by `test/oocc/c/questaddr.c`: every store
  in a statement or a `for` clause went elsewhere against main 884e97770 (both models, plain and -O), and the `for`
  loops that count on them hung until bounded.
- **The search for "unused".** `E_NEED_NONE` decides a load in two places only: `ED_YetToLoad`, which `hieQuest`'s
  arms and `Expression0`'s whole expression use, and `DoDeferred`, which keeps the primary around a deferred `++` only
  if the value is needed. `&&` and `||` pass only the evaluation flags to their operands and load and test each one
  themselves; the comma passes "unused" to both operands, but neither is ever used, and its right operand reaches a
  `?:` only through `hie1`, where the fix applies. So `hieQuest` was the only place a used value was dropped, and the
  fix there covers `&&`, `||` and the comma too (`*(one && !zero ? &a : &b) = 2;`, `*(++c, one ? &a : &b) = 5;` and
  `++c, *(zero ? &a : &b) = 5;` are in questaddr.c). `DoDeferred` now keeps the primary for an arm a `?:` under an
  operator loads (`*(one ? pa++ : pb) = 3`, in questaddr.c).
- **H2, done (afc637d92, a1bea6e90).** A temporary that must live through a call made while arguments are being
  stored (`rd((one ? A : B).arr, 1)`), in one arm of a `?:` or after `&&`, can't be pushed where it's made: the
  argument frame is below it, and the paths join with different stack depths. So the temporaries are a frame of
  their own, made at the function's entry below the first argument's slot with its size a placeholder (the argument
  frames' mechanism, `__vaN`, in every operand that reaches past it), and the size put in at the exit
  (`n816_leave`), when every one is known: each has its own slot, and lives until the function returns. With none,
  the frame's four instructions are taken out and the placeholders with them, and the function is as it was: the
  whole test corpus and the native libraries (358 compiles) are byte-identical but for the new tests. An `asm`
  statement's `%o` of an argument gets the placeholder too (asmstmt.c). The struct is stored into its slot from A
  (and X), and the primary is then its address (`tsc`, `clc`, `adc #n`; in the large model X = 0, bank 0, spec 9.3).
  Found on the way, and fixed by the same step: a member that is itself a 3-byte struct, of a 4-byte one, carried by
  its address, was read from the value too, and copying it stopped the compiler; it now goes through the temporary.
  Unevaluated (`sizeof`'s operand, a dead arm) no temporary is made, as no code is kept there.
  Checked by `test/oocc/c/rvarray.c`; against main it stops the compiler at that copy, and without it 50 of its 53
  checks fail in each build.
- **H3, done (c5777181f).** Natively, a bit-field's check is `bit offset + width <= size * 8`; it is extracted from
  the primary, so it reads only the struct's bytes. The 6502 still stops (the same check, its message's line number
  moved). Checked by `test/oocc/c/bitlong.c`; each read of a field in byte 1 of a 4-byte struct, alone, stopped the
  compiler on main.
- **H4, done (614b7847b).** After "Assignment to rvalue" on a struct, natively, the right side is parsed and no copy
  made. H1's fix already loads a parenthesised struct `?:` under `=`, which took away the crash in
  `(c ? s1 : s2) = t;`; `c ? s1 : s2 = t;` still had it.
- **H5, done (c8cd05628).** Unevaluated, a bit-field of a carried struct keeps its bit-field type and no code, so
  `sizeof` refuses it again; anything else applied to it inside `sizeof` gives the type the named struct's member
  gives (`sizeof((one ? B : C).a + 1)` is `sizeof(B.a + 1)`, checked by hand for `+`, `-`, `!`, a cast, `?:`, `<<`
  and unary `+`, both models).
- **H6, done (c8cd05628).** The array member of a struct that is no lvalue keeps its struct's mark (`E_NOT_LVAL`),
  and `&` refuses it ("Illegal address"); a comma's result of any type is no lvalue. H4-H6 are checked by
  `test/oocc/err/rvaddr.c` (30 lines, one error each; gcc refuses the same lines) and `rvaddrok.c`, in run.sh. Each
  line alone, against main: H4's 3- and 6-byte struct lines stopped the compiler after their error; H5's and H6's
  gave none.
- **Output against main 884e97770** over test/val, ref, misc, oocc/c and oocc/large (468 files; the 6502 plain, -O
  and -Oirs, native small and large, plain and -O; 3,276 compiles each): the 6502's is identical but for
  bitlong.c's failure message (the check's line number); natively only the new tests change (questaddr.c,
  rvarray.c, bitlong.c). The native libraries' 358 compiles are identical.
- **Fuzzing.** A generator of H1 and H2 shapes (scratchpad `ra/rvgen.py`: `?:` addresses under `*`, `->`, `[]`, `=`,
  op=, `++`, `--`, nested, in `for` clauses and arms, through struct rvalues' pointer members; array members of 1-,
  2- and 4-byte structs and unions from a `?:`, a call and an assignment, read by constant and variable index,
  through pointers passed to functions, in arms, in loops) against gcc in all four builds: seeds 900001-901200, 1,200
  agreed; main fails all of 900001-900200. The struct `?:` fuzzer (sgen.py): 905001-905400, 400 agreed. The
  review's (gen.py): 906001-906400, 338 agreed, and 62 used a 3-byte struct as a return type, which cc65 refuses.
- **diff.sh:** small, seeds 820001-822000, 2,000 agreed, and 1,000 promote programs (978 promoted); large,
  822001-824000, 2,000 agreed, and 1,000 promote (982 promoted).
- **H5** was this project's own regression (N4's extraction, plans/struct-rvalue.md); it is recorded here only.
  UPSTREAM-BUGS.md has a row each for H1, H2, H3, H4 and H6.

## The review and the owner's answers (2026-12-07)

The adversarial review of 793d87ac3 found four things (J1-J4); its repros are in
/tmp/claude-1000/s/128337959258/scratchpad/rv/ (pe2.c and pe3.c for J1, h2c.c for J2, sz.c for J3). The owner:

"as recommended"

- **J1 (high, from H2): fixed.** In a function with an H2 temporary, a one-past-the-end address of the
  first-declared local (`buf + 3`, `&buf[3]` with `int buf[3]`) folds to cc65's offset 0, which `StackOperand` took
  for an argument's: it added the temporaries' placeholder, and the address landed that many bytes too far.
  `for (p = buf; p < buf + 3; ++p)` ran 4 times and zeroed the temporary (pe2.c: gcc 31, run816 41); pe3.c's
  `p != buf + 2` hung. The fix decides argument or local from the symbol, not from the offset's sign, on every path
  with a computed offset.
- **J2 (low, from H2): fixed.** An asm statement's `%o` of an argument, in a function with a temporary, followed by
  anything but `+` or the end (`lda %o-1,s`, `lda #<(%o)`) left `__vaN` unresolved, and ca65 refused it.
- **J3 (low, upstream): fixed natively.** `sizeof (x, arr)` gave the array's size, not a pointer's: a comma's right
  operand wasn't converted from array to pointer.
- **J4: accepted, no change.**

### Progress on J1-J3

- **J1** (b78d3fcf3). The paths audited: a local's or an argument's address with a constant folded in reaches the
  code generator only through `g_leasp` (`LoadExpr` of an `E_LOC_STACK` address: `buf + 3`, `&buf[3]`, `&v + 1`, a
  struct member's address `s.b + 2`, a local array passed as an argument) and `g_addaddr_local` (`parseadd`'s three
  forms, a variable index added to a local's address). Both now take `CF_STACKARG` or `CF_STACKLOCAL` from the
  expression's symbol (`CG_StackFlags`: `SC_PARAM` or not), and `AddrOffs` decides the frame of temporaries by it,
  and by the offset only with no symbol (as before). Loads and stores through `SROffs` are unchanged: they reach an
  object's own bytes, a local's below 0 and an argument's from 0 up; the offset of a constant past an object (a
  negative constant on an argument, `&a - 1`) is undefined in C. The large model's bank test (`InFrame`) is
  unchanged. No valid program's native output changed (below).
- **J2** (2bb389a81; it holds J3's hunk in `expr.c` too, which was meant for ba32afcc8: the split by hunks went wrong,
  and history isn't rewritten). `ReplacePlaceholder`, when the name isn't a term of a sum, puts the size in where
  the name stands, bounded by characters no symbol has: `$08+__va15-1+1` is `$08+4-1+1`. With no temporaries the
  name was already taken out textually (`TmpRegionClose`), which handled these forms.
- **J3** (ba32afcc8, UPSTREAM-BUGS.md's row). Natively, `hie0` converts the comma's result as `hieQuest` converts its
  arms (`PtrConversion`): its address is as it was, an rvalue. `sizeof (x, a)` is 2 in the small model and 4 in the
  large, `sizeof (x, "abcdefg")` the same, `sizeof (x, f)` 4 (a function pointer, both models; it was refused), and
  `(x, a)[1]`, `(x, f)(5)` and `fp = (x, f)` work as before.
- **Checks** (`test/oocc/c/rvend.c`, f8afe03a1), against gcc and in all four builds. Each function is made twice, with
  a temporary and, as a control, without. Seen to fail against 793d87ac3, both models, plain and -O: the first
  declared local's end checks with a temporary (an `int[3]` loop ran 4 times; a `long[2]` `!=` loop ran on and
  trapped; `&v + 1` and a member's end missed), the `%o-1+1` and `<(%o)` asm forms with a temporary (ca65: range
  error), and the comma's sizeofs (8, 10 and 12; 8 for the string; `sizeof (x, f)` refused). The last declared
  local, the argument's address and every control were right there too.
- **Output.** Against 793d87ac3 (469 files of test/val, ref, misc, oocc/c and oocc/large, 7 configurations each):
  only rvend.c differs natively (new), and on the 6502 only bitlong's check message's line number in expr.c (it
  stops there on the 6502, as upstream). Against main 884e97770: the same, plus H1-H6's questaddr, rvarray and
  bitlong. The native libraries' 358 compiles are identical to both. No existing test used a comma's array, so J3
  changed none.
- **Fuzzing.** rvgen.py, extended with J1's shapes (end-pointer loops, `<` and `!=`, `p + n` and `&p[n]`, walked back,
  over the first- and the last-declared local array of int16, int32 or uint8, beside an H2 temporary made before or
  after them, then the arguments read): 793d87ac3 failed 34 of seeds 910001-910040; the fix agreed with gcc on all
  of 910001-910600 (600), in all four builds.
- **diff.sh:** small, seeds 829001-830500, 1,500 agreed, and 750 promote (738 promoted); large, 830501-832000, 1,500
  agreed, and 750 promote (730 promoted).

## The narrow review of J1-J3 and the owner's answer (2026-12-07)

The narrow review of 24b5ef682 found J1 and J3 sound, and two faults in J2's `ReplacePlaceholder` (its probes are in
/tmp/claude-1000/s/128337959258/scratchpad/rb/p/: k1.c, j2.c, j2c.c). The owner:

"as recommended"

- **K1 (medium, wrong code; in the build before J2 too): fixed.** With a temporary, an asm statement's
  `lda %o+2-2,s` of an argument is `$08+__vaK+2-2`: the loop that sums the terms took `__vaK` for one and read
  `2-2` as 2, dropping the `-2` (`lda 4+$08,s`, not $0A).
- **K2 (low, a build failure): fixed.** `lda #<(%o+1)` with a temporary lost its `)`; two arguments' `%o` in one
  operand (`lda #%o-%o`) had only one placeholder replaced with a temporary, and only the first taken out without.
- The fix, one change in `ReplacePlaceholder` with no further review round: no summing; every `__vaN` bounded by
  characters no symbol has is replaced by its size, and with no temporaries every one is taken out.

### Progress on K1, K2

- **The fix** (8cd3fa83b, in `ReplacePlaceholder` and its no-temporaries branch in `TmpRegionClose`). The summing
  loop is kept, but only for a sum of simple terms (decimal, a name, `$` and hex): the code generator's own stack
  operands are such sums, and the optimizer reads them folded (`n,s`), so removing the fold would have changed every
  function with a temporary or an argument frame; an asm statement's plain `%o` (`$08+__vaN`) is one too, and folds
  as before. Every other operand is substituted textually: every placeholder bounded by non-symbol characters, and an
  argument's `$08+__vaN` as the single number it is (`$0A`), so that `#%o-%o` subtracts the whole offset (the
  substitution alone gave `$08+2-$03+2`). With no temporaries every `+__vaN` is taken out.
- **Checks** (`test/oocc/c/rvend.c`, 4736c8b65): `%o+2-2`, `%o+1*2-2`, `<(%o+1)` and `#%o-%o`, beside J2's `%o-1+1`
  and `<(%o)`, with and without a temporary, in all four builds. Against 24b5ef682, each form alone, both models,
  plain and -O: `%o+2-2` and `%o+1*2-2` read the wrong word with a temporary (K1); `<(%o+1)` didn't assemble; `%o-%o`
  didn't link (`__vaN` left unresolved, with and without a temporary). All right now.
- **Output** against 24b5ef682 (469 files, 7 configurations; the 358 library compiles): identical, but for
  rvend.c natively, and in it, beside the new checks, J2's own asm operands' text: `$08+2-1+1,s` is now `$0A-1+1,s`
  and `<($08+2)` is `<($0A)`, the same values.
- **Fuzzing:** rvgen.py, seeds 915001-915300, 300 agreed. **diff.sh:** small 836001-837000, 1,000 agreed, and 500
  promote (485 promoted); large 837001-838000, 1,000 agreed, and 500 promote (490 promoted).

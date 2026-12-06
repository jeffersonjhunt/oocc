# C4: far data, the large data model — plan

BRIEF.md's stage C4: "Far data pointers (a `far` qualifier or a large data model); done when: tests for data across
banks". The owner's go: "start C4's plan" (2026-12-05), after C3 merged (main fb6ee22e9).

## What is already decided

- **C1(a), question 1 and its follow-up (plans/c1-codegen.md, the owner: "as recommended"):** v1 keeps 16-bit data
  pointers with every C object in bank 0 and DBR 0; of four roads to other banks, **C4 plans on (A), a large data
  model**: every data pointer 24-bit, plain C, with a `far` qualifier (B) possibly later as a speed option.
- **The ABI reserves it** (spec/abi-65816.md section 9): a far data pointer is 24 bits stored in **4 bytes** (byte
  3 is 0); passed as a 4-byte argument (A and X when first, a 4-byte slot otherwise) and returned in A (low 16) and
  X (bank), as a function pointer and a `long` are; **an object never crosses a bank**, so pointer arithmetic
  changes only the low 16 bits; dereferenced by `[r0],y` through the direct page. "Nothing in v1's code depends
  on this ... adding the type in C4 adds rules and changes none."
- **Why it matters (oodos `hw/future/oodos2.md`, D2 and D3):** OOFS needs 24-bit data pointers (its context and
  node buffers live wherever OODOS puts them; a file call's buffer is the program's, in any bank), and OODOS's
  loader puts a program's data segment in any bank and sets **the data bank to the data segment's**, while the
  stack and direct page come from bank 0's pool. v1's programs can't run under it. D2 kept vbcc, to be revisited;
  vbcc's own default is its large data model.

## What is there now (main fb6ee22e9)

- **The front end has one data pointer size** (`SIZEOF_PTR`, `datatype.h`: an `int`'s), and function pointers
  apart since C1(d) (`SIZEOF_FUNCPTR816`, 4; `IsTypeFuncPtr` at their uses in `expr.c`, `typeconv.c`,
  `datatype.c`). A data pointer of 4 bytes goes through every place a pointer is loaded, stored, pushed,
  compared, added to, dereferenced, converted or passed.
- **The code generator** (`src/cc65/codegen816.c`) reaches globals by `a:` (absolute, through DBR 0), locals by
  `n,s`, and a pointer's target by `a:$n,y` with the pointer in Y (`n816_getind`, C3(b)) or through `r0`; all
  16-bit addresses in bank 0.
- **The library** (`libsrc/native816/`): crt0, the runtime helpers, PDCLib, C3(a)'s `memcpy`/`memmove`/`memset`
  (MVN with both banks 0) and `memcmp`; `lib/native816.lib` for run816 and `lib/oo2.lib` for the OO-2's monitor.
  `n816_hostio`'s buffer is already a 24-bit address (C1(e2)).
- **The link** (`lib/native816.cfg`, `lib/oo2.cfg`): code in banks 1-3; `RODATA`, `DATA`, `BSS` in bank 0 RAM,
  copied there by crt0.
- **run816** (`util/run816/run816.cpp`, oocc's): RAM at `$0000-$EFFF` and in banks 1-15; it writes `argv` as
  16-bit pointers into bank 0.
- **The gate** takes under two minutes on this machine; the native suites' second run (`OOCC_OPT=-O`) takes about
  ten seconds.

## The design

**A second data model, chosen by an option** (question 1), the large one built to section 9's rules:

- **Data pointers 24-bit in 4 bytes**, byte 3 always 0 (a conversion from an integer clears it). `size_t` and
  `ptrdiff_t` stay 16-bit: no object is over 64 KB, and none crosses a bank.
- **Static data in one data bank, DBR pointing at it** (question 2): globals by `a:` as now, through DBR; the
  address of a global is its 16 bits with DBR's bank. Locals stay on the stack in bank 0 by `n,s`; the address of
  a local is bank 0's. The heap and any buffer can be in any bank.
- **Dereferencing by `[r0],y`**, the pointer in `r0`-`r0+2` (direct page, bank 0); a pointer's arithmetic in its
  low 16 bits; equality on all 24, order on the low 16 (question 3).
- **The library built twice**, one per model; the large model's `memcpy`/`memmove`/`memset` copy between any banks
  (question 4); crt0 copies `DATA` and `RODATA` into the data bank and sets DBR to it; `malloc`'s heap in banks of
  its own.
- **run816** writes `argv` as 4-byte pointers for a large-model image (marked by the image, or an option).

**Units** (question 5), each its own branch, gate and review:

- **C4(a), the convention:** spec/abi-65816.md section 9 written out as the large model's rules (sizes, where each
  kind of object lives and what DBR holds, conversions, comparison, the library's and crt0's duties, `argv`), class
  `interface`: reviewed by the owner before the back end is written to it, as C1(a)'s was.
- **C4(b), the compiler:** the option, the 4-byte data pointer through the front end, the large model's templates;
  the native suites built large under run816.
- **C4(c), the library and the link:** the large model's crt0, runtime, PDCLib, the far `mem*`, `.cfg` files with
  the data in a bank of its own, run816's `argv`.
- **C4(d), across banks and the trial:** tests that put data in several banks (globals in the data bank, heap
  blocks in two others, locals in bank 0, pointers to each passed, compared, copied between); oodos's S1 trial built
  large, byte-identical to the host's, its figures beside vbcc `-O0`'s and oocc's small model's.

## Tests

- Every native suite (`run`, `val`, `pdclib`, `ref`, `misc`, the OO-2's library tests) in both models, plain and
  with `-O`: four runs instead of two, about twenty seconds more in the gate.
- C4(d)'s tests across banks, each seen to fail against a plausible mistake (a pointer's bank dropped on a store,
  a far `memcpy` copying within one bank, equality on 16 bits).
- The S1 trial in both models.
- The 6502's output unchanged, as always.

## Risks

- **Speed:** every pointer is a pair of registers and every dereference goes through `r0`; liboofs is pointer-heavy.
  The large model will be slower than the small one; the trial's figures say by how much, against vbcc's large
  model (its default), which is the comparison D2 needs.
- **Templates built for one size:** each place a data pointer is assumed 2 bytes must be found; a missed one is a
  pointer cut to 16 bits, often right by luck while all data is in one bank. C4(d)'s tests put data in several
  banks so that luck runs out.
- **DBR not 0:** library and runtime code that reaches bank 0 by `a:` (the direct page's neighbours, the `mem*`
  stubs) would read the data bank instead under the large model; each must say which bank it means.

## Questions for the owner (2026-12-05)

1. **The two models.**
   - (a) Both, chosen by an option (e.g. `--data-model large`), the small model the default as now; both
     maintained, both in the gate.
   - (b) Large only: the small model goes, and every native program is large.
   - (c) Both, the large model the default.

   **Recommended: (a).** The small model is faster, it is what C2's and C3's figures and every suite rest on, and
   the large one can be added beside it without changing it; OODOS's build names the option. The default can move
   when D2 is decided.
2. **Where the large model's static data lives.**
   - (a) In one data bank, DBR pointing at it, globals reached by `a:` (16-bit, through DBR) as now: static data up
     to 64 KB a program; the heap and buffers in any bank.
   - (b) Anywhere, every global reached by long addressing (`f:`), DBR unused: static data past 64 KB, a byte and a
     cycle more for each global's access.

   **Recommended: (a).** It is what OODOS's loader already does (the data bank is the data segment's), it keeps
   globals' code as it is, and liboofs's static data is a few KB; its big objects come from OODOS.
3. **Pointer comparison and integer conversions in the large model.**
   - (a) `==` and `!=` on all 24 bits; `<`, `<=`, `>`, `>=` and a pointer difference on the low 16 (C defines them
     only within one object, which never crosses a bank); `size_t` and `ptrdiff_t` 16-bit; a pointer converts to and
     from `long` (24 bits, byte 3 cleared), and to `int` with a warning that the bank is lost.
   - (b) As (a), but order on all 24 bits too (pointers into different objects ordered by address).

   **Recommended: (a).** It is C's rule and the cheaper code; (b) costs a second compare on every pointer loop's
   test for an order C doesn't promise.
4. **The large model's `memcpy`, `memmove` and `memset`.** MVN and MVP take their banks as operands, so a copy
   between banks chosen at run time needs them written somewhere.
   - (a) A stub in the data bank, its banks written per call, as C3(a)'s `oo2_farcopy`: 7 cycles a byte; not safe
     if an interrupt handler calls them while another call is under way (it rewrites the stub).
   - (b) A word loop by `[r0],y` and `[r1],y`, no MVN: about 23 cycles a word (`lda [dp],y` 7, `sta [dp],y` 7, two
     `iny`, the count and the branch), nearly 12 a byte, 1.6 times MVN; safe anywhere.
   - (c) MVN through a stub built on the stack per call (four bytes pushed: `MVN`, its banks, `RTL`; then `JSL` to
     it in bank 0): 7 cycles a byte and a few dozen a call more than (a); safe anywhere, as each call has its own.

   **Recommended: (c).** MVN's speed and (b)'s safety: OODOS's drivers may well be C, and copy in interrupt context
   (D5 doesn't say yet). Code run
   from the stack is ordinary on the OO-2 (bank 0 RAM, no protection). To be measured in C4(c) against (a) and (b);
   if it disappoints, the plan comes back to you.
5. **The units.** (a) C4(a) the convention, reviewed by you before code; C4(b) the compiler; C4(c) the library and
   the link; C4(d) the tests across banks and the S1 trial, large. (b) One unit for all of it.

   **Recommended: (a).** The convention is what OODOS will build against, so it is settled first; the others are
   each a reviewable size.
6. **What C4 is done with.**
   - (a) BRIEF's condition (tests for data across banks), the native suites in both models, and the S1 trial built
     large, byte-identical to the host's, with its figures beside vbcc's. Running oocc programs under OODOS (its
     `.816` format and loader, D3) is not C4's: it is a later stage or oodos's, with the figures in hand.
   - (b) As (a), and an oocc program run under OODOS 2.x on the emulated OO-2 as part of C4.

   **Recommended: (a).** OODOS's `.816` format is oodos's interface and its loader oodos's code; C4 gives D2's
   revisit its figures, and the OODOS road is planned with oodos once D2 says which compiler OODOS uses.

The answers are recorded verbatim below before code.

## The owner's answers (2026-12-05)

"For C4 as recommended."

1. (a) Both models, chosen by an option; the small model the default; both in the gate.
2. (a) Static data in one data bank, DBR pointing at it, globals by `a:`.
3. (a) `==`/`!=` on 24 bits; order and difference on the low 16; `size_t`/`ptrdiff_t` 16-bit; pointer to and from
   `long` with byte 3 cleared, to `int` with a warning.
4. (c) MVN through a stub built on the stack per call; measured in C4(c) against (a) and (b), back to the owner if
   it disappoints.
5. (a) Four units: C4(a) the convention (owner-reviewed before code), C4(b) the compiler, C4(c) the library and
   link, C4(d) the tests across banks and the S1 trial.
6. (a) Done: BRIEF's condition, the native suites in both models, S1 built large byte-identical with figures beside
   vbcc's; running under OODOS is not C4's.

## C4(a): the convention

Written into spec/abi-65816.md section 9 (it replaces section 9's reservation; the status line and the intro name
the two models). Class `interface`: the owner reviews it before C4(b) writes code to it. It follows the answers
above and oodos's S7 loader (`hw/future/s7-loader.md`: the data bank is the data segment's, relocations a high byte,
a bank byte or a 24-bit address, segments within a bank and on a page or a bank's start, a segment up to 65,536
bytes).

Writing it out raised six points the plan's questions didn't settle; each is in the section as recommended below,
and changes if the owner answers otherwise.

### Questions on C4(a) (2026-12-05)

1. **The option and the macro.** `--data-model large|small` (small the default), `__OOCC_LARGE__` predefined in the
   large model. **Recommended: as written.**
2. **A link-time guard against mixing models.** Each compiled object imports `__oocc_model_small` or
   `__oocc_model_large`; only that model's crt0 exports it, so a small object linked with the large library (or the
   reverse) fails to link. It adds one `.import` line to every small-model object's assembly (no code, no bytes),
   and the OO-2's and run816's crt0s and the S1 trial's own glue, if it has a crt0, export the symbol.
   (a) The guard, as written. (b) No guard: the library's name is the only protection. **Recommended: (a)**; a
   mixed link would otherwise run with every pointer argument's size wrong.
3. **No C object includes a bank's last byte (`$xxFFFF`). This corrects a fact behind answer 3.** The plan said
   ordering on the low 16 bits is enough for everything C defines. It isn't quite: C defines `p < end` for a
   pointer one past an object's end, and an object ending at `$xxFFFF` has that pointer at `$xx0000` in the low 16
   bits, smaller than every pointer into the object. `for (p = a; p < a + n; p++)` would then never run. The
   section adds the rule that no object includes that byte: the link's data bank at most 65,535 bytes, `malloc`
   never handing out a block ending there, and a buffer from OODOS's `MEM_ALLOC` (whole pages, so it can end
   there) used as a C object only up to the byte before. (a) The rule, as written; answer 3 stands. (b) Ordering
   on all 24 bits after all (answer 3(b)), which doesn't fix it either: the bank doesn't carry, so the one-past
   pointer is still `$xx0000`. (c) Pointer arithmetic carries into the bank (24-bit adds): it fixes it, at a second
   add on every pointer step. **Recommended: (a).** The cost is one byte a bank, and the only case a program meets
   is a `MEM_ALLOC` buffer filling a bank to its end and walked by `<`.
4. **Static data as one segment under OODOS.** Constants, initialised data and BSS all in the data bank, so a
   large-model `.816` has one data segment (BSS its zeroed tail), not separate constants and BSS segments in other
   banks as vbcc's link makes them. **Recommended: as written**: `a:` through DBR reaches all static data, and it
   is 64 KB at most, as answer 2 chose.
5. **A cast between a data pointer and a function pointer stays an error** in the large model, though both are 4
   bytes. **Recommended: as written**: one rule for both models.
6. **run816 unchanged:** it keeps writing `argv` as 16-bit pointers into bank 0, and the large model's crt0 widens
   them into a 4-byte array. The plan said run816 would write 4-byte pointers for a large image. **Recommended: the
   crt0**, since it needs no marker in the image and no change to run816.

### The owner's answers on C4(a) (2026-12-05)

"as recommended"

1. `--data-model large|small`, small the default; `__OOCC_LARGE__` in the large model.
2. (a) The link-time guard: each compiled object imports its model's symbol, which only that model's crt0 exports.
3. (a) No C object includes a bank's last byte; answer 3 stands.
4. Static data as one segment under OODOS.
5. A cast between a data pointer and a function pointer stays an error.
6. run816 unchanged; the large crt0 widens `argv`.

Section 9 is agreed as written. Its status line says so from this commit.

## C4(b): the compiler (the owner's go, 2026-12-06: "go C4(b)")

The compiler side of spec/abi-65816.md section 9, the large model, on this branch after main's C3(e)
(c583b3f62, merged in f3497baa6). The design choices below are the conventional ones under section 9; none
changes the convention.

**What is there.** The front end has one data pointer size (`SIZEOF_PTR`, `datatype.h`) and passes pointers to the
code generator as `CF_PTR` (= `CF_INT`, about 27 uses in `expr.c`, `assignment.c`, `codegen.c`, `typecmp.c`,
`typeconv.c`). Function pointers have been 4 bytes since C1(d), handed to the generator as
`CF_LONG | CF_UNSIGNED` (`expr.c`'s `TypeOf`), so every load, store, push, argument and result of a 4-byte pointer
already exists. The generator's dereferences use DBR: `a:$n,y` with the pointer in Y (`n816_getind`), `(r0),y` and
`(r1),y` (`n816_putind`, `n816_addeqind`, `n816_copy`, `CopyBytes`).

**The design.**

1. **The option** `--data-model large|small` (main.c), `__OOCC_LARGE__` predefined in the large model, and a
   global the rest reads (e.g. `DataModelLarge`). The small model's code is unchanged but for 9.1's model import.
2. **A data pointer is, to the code generator, an unsigned long** in the large model, as a function pointer is:
   `SIZEOF_PTR` 4 there (a function of the model, not a constant), and `CF_PTR`'s uses giving the model's pointer
   flags. Loads, stores, pushes, arguments, results, `==` and `!=` reuse the long templates.
3. **Arithmetic and order, correct first.** `p + i` by the long path, the index widened by its own type
   (sign-extended if signed) and scaled; `p - q` as a long difference narrowed to `ptrdiff_t`; `<`, `>` by the long
   compare. These are right for everything C defines, since an object never crosses a bank and no object includes a
   bank's last byte (9.3), so the high word never changes. 9.5's cheaper forms (the low word only) are an
   optimisation, measured, and only if the first version is right everywhere.
4. **Dereferencing by long addressing** (9.4): new large-model forms of `n816_getind`, `n816_putind`,
   `n816_addeqind`, `n816_copy` and `CopyBytes` through `[r0],y` and `[r1],y` with all 24 bits stored. Static data
   reached by name stays `a:` through DBR; locals stay `n,s`.
5. **Addresses** (9.3): of a static object `.loword(sym+offs)` in A and `^sym` in X; of a local, S plus its offset
   in A and 0 in X.
6. **Conversions** (9.5): from an integer of 16 bits or less, zero-extended; from a long, byte 3 cleared; to an
   integer of 16 bits or less, the low word with a warning; between data and function pointers, the C1(d) error.
7. **The model guard** (9.1): each compiled object imports `__oocc_model_small` or `__oocc_model_large`;
   `libsrc/native816/crt0.s` and the OO-2's crt0 export the small one (a library change C4(b) needs so that small
   programs still link; the rest of the large library is C4(c)).
8. **The peephole pass under the large model:** each C3(c) step checked against the large model's code; a step
   that assumes a 16-bit pointer in A or Y is kept off in the large model, and the plan says which.
9. **Sizes past 16 bits:** `n816_copy`'s and `CopyBytes`' limits unchanged; a large frame's (section 6) `(r0),y`
   becomes `[r0],y` with bank 0.

**Tests.** The large model can't link the C library until C4(c), so C4(b) runs what needs none:

- `test/oocc/large/`: a test-only crt0 for run816 (static data copied into **bank 2**, DBR set to it, BSS cleared,
  `__oocc_model_large` exported; no argv, no `exit`'s library), its link config, and a script that builds every
  library-free test in `test/oocc/c/` (those with no `#include`, 30 of 40 today) in the large model and runs it,
  plain and with `-O`, in the gate. With static data in bank 2 and the stack in bank 0, a pointer whose bank is
  lost or taken from DBR reads the wrong bank.
- New large-model tests there: pointers to locals (bank 0), to static data (bank 2) and to a buffer in a third
  bank (made from a long); passed, returned, stored in structs and arrays, compared (`==` across banks with equal
  low words, which must differ), subtracted, indexed, copied between banks (struct assignment), and through
  `->`; a frame past 255 bytes. Each seen to fail against a plausible mistake: a pointer's bank dropped on a store,
  `==` on the low word only, a dereference through DBR, a struct copy within one bank.
- **The small model unchanged:** every native suite as now, and the small model's assembly for `test/oocc/c` and
  `test/val` identical before and after but for the one `.import` line; the 6502's output identical.
- The differential suite in the large model needs `printf`: C4(c).

**Done:** both gates pass with the large run in them; the tests above seen to fail as said; the small model's and
the 6502's output as said; a fresh adversarial review.

## C4(b) progress

- **1. The option, the macro, the guard** (design points 1 and 7): `--data-model small|large` (main.c; `large`
  without `--native816` is refused), `DataModelLarge` (global.c), `__OOCC_LARGE__` in the large model. The model
  import is `.forceimport __oocc_model_small` (or `_large`) in every native file's preamble: ca65 drops a plain
  `.import` nothing references, so it is forced, as `__STARTUP__`'s is. Both crt0s (run816's and the OO-2's) export
  `__oocc_model_small`. Checked: the small model's assembly for test/oocc/c and test/val, plain and `-O`, differs
  from main's by that line alone (702 files), and the 6502's for test/val, test/ref and test/misc, plain and
  `-Oirs`, not at all.
- **2. The pointer through the front end** (points 2 and 3): `SizeOf` gives a data pointer 4 bytes in the large
  model (`SIZEOF_DATAPTR816L`; `SIZEOF_PTR` itself is left the int's, as only upstream's 6502 paths still use it),
  `CG_TypeOf` gives a pointer, an array's address and a struct's address `CF_LONG | CF_UNSIGNED`, `CF_PTR` is the
  model's (`DataModelLarge? CF_LONG : CF_INT`; codegen.h, not a constant now), and `LoadExpr` loads every address
  as 24 bits. Pointer arithmetic: the index made a long by its own type, then scaled as a long (`ScaleIndex` in
  expr.c, and the same in assignment.c's `+=` and `-=`): scaling in 16 bits and widening after is wrong for a
  C-defined case (`p -= 20000` on a `short *` 40,000 bytes into a 60,000-byte array carries into the bank).
  `p - q` is a long difference, scaled as a long and then narrowed to `ptrdiff_t`, as point 3 says; a power of two
  is an arithmetic shift (a pointer difference is an exact multiple of the size, so no helper call). **This
  corrects a shortcut I first took and 9.5's cheaper form:** the low words' difference scaled in 16 bits (what 9.5
  calls `p - q` on the low 16 bits, and what the small model does) is wrong for an object over 32 KB whose
  elements are wider than a byte: 30,000 shorts apart is 60,000 bytes, negative as an int (farptr.c's 34). `<`
  and `>` are the long compare. **Found beyond the plan:** `?:` with an integer null pointer
  constant beside a data pointer (`c ? p : 0`) loaded the 0 as an int, X left as it was (peephole.c's 37 failed);
  it is widened now as C1(d) widens it beside a function pointer.
- **3. Addresses and dereferences** (points 4, 5 and 9): an address is A and X (`.loword`/`^` for a static, X 0
  for a local: `n816_leasp`); `n816_getind`, `n816_putind`, `n816_addeqind`, `n816_copy` and `n816_initauto`'s
  copy go through `[r0],y` or `[r1],y` with all 24 bits stored (r0 and r1 as before, r3 untouched); an address
  added to an index (`n816_addaddr_local`, `n816_addaddr_static`) is a long add. A numeric address
  (`E_LOC_ABS`: `*(int *) 0x0F00`) is `f:$00_0F00` in the large model, not `a:`, which DBR would put in the data
  bank (bss.c's `(int *) 0x0F00` is one); `ldx`/`stx` have no long mode, so its long loads and stores go through A.
  Point 9's large frames: the code generator has none in either model yet (an operand past 255 bytes from S is
  `n816_todo`), so there is nothing to change; a local array past 255 bytes is reached through its address, which
  the large model makes 24-bit (bank 0).
- **4. Conversions** (point 6, typeconv.c): an integer of 16 bits or less made a data pointer is zero-extended
  (the small model's 16 bits, bank 0), a long has byte 3 cleared (`and` of X), constants alike; a data pointer made
  an integer narrower than 24 bits warns that the bank is lost; between data and function pointers the C1(d)
  error stands. An object's address made a long and back (`(char *) (long) buf`, `+ 1`) is left as it is, since
  it is 24 bits already: converted at run time, it was refused as a static initialiser (farptr.c's 37 and 38
  check the initialisers).
- **Found beyond the plan:** the front end folds a constant added to a local's address made a long into the
  local's offset (`(long) lbuf + 0x20000L`), and `n816_leasp` cut it to 16 bits; it adds the high word now (with
  the carry), and `n816_addaddr_local` likewise.
- **5. The harness** (test/oocc/large/: crt0.s, large.cfg, run.sh): the 30 library-free tests of test/oocc/c pass
  in the large model, plain and `-O`, with static data in bank 2 (from $02:1000) and DBR set to it; run.sh is in
  the gate both ways. bss.c's `(int *) 0x0F00` is reached by `f:` there.
- **6. The tests across banks** (farptr.c, farcopy.c, bigframe.c), each seen to fail, plain and `-O`, against a
  compiler broken in a scratch copy (never on the branch):
  - a pointer's bank dropped on a store through a pointer (`n816_putind`'s high word not stored): farptr.c 9;
  - `==` on the low word only (the long compare's `cpx` left out in the large model): farptr.c 16;
  - a dereference through DBR (`n816_getind`'s `[r0],y` made `(r0),y`): farptr.c 3, farcopy.c 1, bigframe.c 1;
  - a struct copy within one bank (`n816_copy`'s destination given the source's bank): farcopy.c 2;
  - a local's address given the data bank (`n816_leasp`'s X 2, not 0): bigframe.c 1, farptr.c 2, farcopy.c 1;
    with X left as it was instead, bigframe.c passes by luck (X was 0) and farptr.c 3 and farcopy.c 3 fail;
  - an integer made a pointer sign-extended (`FarPtrFromInt` without `CF_UNSIGNED`): farptr.c 30;
  - an index scaled in 16 bits before it is made a long (`ScaleIndex`'s order swapped): farptr.c 32; the same in
    the compound assignment's path (assignment.c, `*hp -= n`): farptr.c 35.
  Each also fails some of the 30 shared tests, but for the last two, which only farptr.c catches.
- **7. The peephole pass in the large model** (point 8; codeopt816.c's top comment): the steps follow registers
  and flags, not what a pointer means. Checked against the large model's templates:
  - kept on, as they are: BoolBranch and BranchOverJump (a compare's 0 or 1 and its branch; a long compare's
    result is an int in A like any other), the jump steps and DeadCode (cc65's, width-free), StoreLoad and
    LoadStore (adjacent stores and loads of one stack slot or pseudo-register: the new templates' `sta r0`,
    `stx r0+2` and `[r0],y` don't match them), CmpZero (`lda [r0],y` sets N and Z from A as any load does;
    `Effect` knows `[dp],y` reads Y) and UnusedWrites (a call or `rtl` reads X, so a pointer result in X is
    live; a pointer's `ldx` or `stx r0+2` goes only when X is dead);
  - **kept off: TableIndex**. Its pattern is a table's 16-bit address in Y read by `a:$n,y` through DBR, the
    small model's `n816_getind`; the large model's templates never make it (an address is 24 bits there and a
    load through it is `[r0],y`), and out of a template (inline assembly) the address's bank isn't known. Off,
    the large model's `-O` code for test/oocc/c, test/oocc/large and test/val is the same as with it on.
  The library-free suite passes with `-O`, and each mutant above fails it with `-O` as without.
- **What it costs, a first feel** (not C4(d)'s measure): four library-free tests built each way and linked with
  the same test startup (test/oocc/large/crt0.s, and a copy of it for the small model with data in bank 0), the
  program's code and run816's cycles for the whole run:

  | Test | small | small `-O` | large | large `-O` |
  |---|---|---|---|---|
  | pointers.c | 969 B, 2,476 | 678 B, 2,155 | 1,241 B, 3,498 | 929 B, 3,096 |
  | structval.c | 3,857 B, 7,020 | 2,773 B, 6,002 | 4,223 B, 8,180 | 3,116 B, 7,114 |
  | crcloop.c | 7,523 B, 4,482,482 | 5,812 B, 3,921,826 | 7,961 B, 4,523,017 | 6,226 B, 3,962,441 |
  | longtable.c | 18,275 B, 4,127,810 | 15,715 B, 4,059,164 | 25,210 B, 4,766,866 | 22,792 B, 4,698,106 |

  Pointer-heavy code is 35-45% larger and slower; code that reaches its data by name (crcloop.c) about 1%. The
  cheaper forms of 9.5 (arithmetic and order on the low word) are not done: they are point 3's later
  optimisation.
- **8. The small model and the 6502, proved unchanged** at the branch's end against main's compiler (c583b3f62):
  the small model's assembly for test/oocc/c and test/val, plain and `-O`, differs by the model import line alone
  (702 files); the 6502's for test/val, test/ref and test/misc (`-t sim6502`, plain and `-Oirs`) and for
  libsrc/common, c64, cbm and conio (`-t c64 -Oirs`, and upstream's `--cpu 65816 -O`) not at all.
- **Left for later, as the plan says:** 9.5's cheaper forms (arithmetic and order on the low word, where they give
  the same result), measured, once C4(c) and C4(d) give the large model its library and its trial; the differential
  suite in the large model (needs `printf`: C4(c)). Large frames (an operand past 255 bytes from S) are refused in
  both models, as before; section 6 and 9.4 now say so (review F5).
- **9. The review of 1535d4042** (the owner, 2026-12-06, "as recommended" on all seven findings):
  - **F1:** a constant under 64K added to a local's address made a long is folded into the offset, and
    `n816_leasp`'s shortcut (`ldx #$0000`, no carry) dropped its carry into the bank. The shortcut is now taken only
    for an offset within the frame (`InFrame`: from StackPtr to the arguments' end); any other is added as a long.
    farptr.c 39. A cost: `va_start`'s address (just past the fixed arguments) takes the long add, 4 bytes more
    (c/varargs.c), correct either way.
  - **F2:** OptUnusedWrites took `lda [r0],y` as a pseudo-register load, so `-O` dropped a volatile read whose value
    was unused. It now takes only immediate, stack-relative, and direct or absolute pseudo-register operands, as
    SameSlot does. The small model's `-O` output is unchanged. volread.c, counted by run.sh with `-O`. This
    corrects item 7's "UnusedWrites ... kept on, as it is".
  - **F3:** the native library's assembly taking bank-0 pointers (string/memcpy, memset, memmove, memcmp; setjmp;
    sys/host.s) imports `__oocc_model_small`; rt816.s and oo2/bios.s are model-free. run.sh checks a large object
    with only the small memcpy fails to link.
  - **F4, the spec amended (the owner, 2026-12-06, "as recommended" on review F4):** 9.5 now says `p - q` is exact
    for any object (the long difference, then narrowed), that arithmetic and order may use all 24 bits as the bank
    never changes in any case C defines, and that the low-16-bit forms are an optimisation only where they agree.
    The low-16-bit `p - q` is wrong for an object over 32 KB of elements wider than a byte (farptr.c 34).
  - **F5:** section 6's large-frame path and 9.4's large-model form of it are marked not yet built.
  - **F6:** ParseVoidInit counted a 4-byte address as 2; natively it now counts what AddrType stores. farptr.c 40.
  - **F7:** run.sh's floor is the 34 tests that run; a test/oocc/large test with `#include` fails, and so does a
    missing lib/native816.lib.

## C4(c): the library and the link (the owner's go, 2026-12-06: "go C4(c)")

On branch `feat/c4c-library`, off main 316c3cfdb (C4(a)-(b) merged). It carries out spec section 9.7 and the
owner's answer 4. The choices below are the conventional ones under section 9.

**The design.**

1. **The library built twice** by `make -C libsrc native816`: `lib/native816.lib` and `lib/oo2.lib` as now (small),
   and `lib/native816-large.lib` and `lib/oo2-large.lib` (large), each with its `.cfg`
   (`native816-large.cfg`, `oo2-large.cfg`). The C sources are compiled once per model into their own work folders.
   Each assembly source is assembled once per model too: a symbol given on ca65's command line selects the model,
   and the source imports `__oocc_model_small` or `__oocc_model_large` accordingly (9.1). Model-free sources
   (rt816.s, oo2/bios.s) are shared.
2. **The large crt0s** (run816's and the OO-2's): copy `RODATA` and `DATA` into the data bank and clear `BSS`, set DBR
   to the data bank, export `__oocc_model_large`, and give `main` an `argv` of 4-byte pointers. run816's crt0
   widens the 16-bit `argv` run816 writes into bank 0 (C4(a) answer 6).
3. **The link configs**: in `native816-large.cfg`, static data in **bank 2** at most 65,535 bytes (`RODATA`, `DATA`
   and `BSS` together, 9.3), the heap in a bank of its own, the stack and direct page in bank 0, code in banks 1
   and up as now. `oo2-large.cfg` is the same shape for the OO-2's RAM.
4. **The heap** (`stdlib/heap.c`): 24-bit blocks in a heap bank, no block ending at a bank's last byte (9.3).
   Bounds are exported by crt0 as now (`_oocc_heap_lo`/`hi`, 4-byte pointers in the large model).
5. **`memcpy`, `memmove` and `memset` between any banks** (answer 4, (c)): MVN or MVP through a 4-byte stub built on
   the stack per call (`MVN`, the two banks, `RTL`) and called by `JSL` into bank 0. **Measured** against (a), a
   stub in the data bank, and (b), a `[dp],y` word loop: cycles per byte and per call, for copies of 1, 16, 256
   and 4,096 bytes, within a bank and across banks. If (c) is not within a few percent of (a) for copies of 16
   bytes or more, it goes back to the owner before it is kept. `memcmp` and `setjmp` take 24-bit pointers.
6. **The system layer** (`sys/`, run816's mailbox, and the OO-2's `oo2/sys.c`): 24-bit buffers throughout. C1(e2)
   made the host I/O buffer a 24-bit address already.
7. **PDCLib and the rest of the C library** compiled large. Each place that assumes a 2-byte pointer is fixed for
   both models alike where possible, and under `__OOCC_LARGE__` only where it must be, recorded in
   `pdclib/README-oocc.md`.

**Tests.**

- Every native suite in both models: `test/oocc/run.sh`, `val.sh`, `pdclib.sh`, `ref.sh`, `misc.sh` and the OO-2's
  `test/oo2/lib.sh`, selected by an environment variable (e.g. `OOCC_MODEL=large`), each plain and with `-O`.
  The gate runs them all: four passes instead of two.
- `test/oocc/diff.sh` in the large model too: its own build pairs (plain against `-O`) with `--data-model large`,
  once in the gate. The seed count is set so the x86-64 gate stays reasonable (measure it).
- New tests: the far `mem*` across banks (the data bank, bank 0 locals, the heap bank, a third bank), overlapping
  `memmove` both ways in each, `memset` at a bank's end, lengths 0, 1, odd, even and 64 KB-1, each seen to fail
  against a plausible mistake (the banks swapped, MVN where MVP is needed, a stub built in the data bank and
  overwritten by a nested call). `malloc` blocks in the heap bank, freed and reused, none crossing or ending at a
  bank's top. `argv` in the large model.
- The small model and the 6502 unchanged: the small library's objects identical but for model-symbol lines, and
  the 6502 output as always.
- The S1 trial stays small here (built large in C4(d)).

**Done:** both gates pass with the four passes and the large differential run; the tests above seen to fail as
said; the `mem*` measurement recorded here, with (c) kept or brought back to the owner; a fresh adversarial review.

## C4(c) progress

- **1. The library built for both models** (design point 1): `make -C libsrc native816` builds `lib/native816.lib`,
  `lib/oo2.lib` and their configs as before, and `lib/native816-large.lib`, `lib/oo2-large.lib`,
  `native816-large.cfg` and `oo2-large.cfg`. The Makefile's rules are one template instantiated per model; the C
  sources are compiled into `libwrk/native816-large` and `libwrk/oo2-large` with `--data-model large`, the
  assembly sources assembled with `-D __OOCC_LARGE__=1`, which selects their large code and the model symbol they
  import or export; `rt816.s` and `oo2/bios.s` are model-free, one object each in both models' libraries (the
  OO-2's BIOS entries keep any DBR, oo-2 `hw/bios.md`). **The small library unchanged:** every C object's
  assembly is byte-identical to main's (316c3cfdb), both libraries' members are in the same order, and each
  assembly source, assembled from main and from the branch, emits the same bytes (ca65's listing) with the same
  imports and exports (od65): the model lines are `.ifdef`s, and the small model's code is the `.else`.
- **2. The large startup and link** (points 2 and 3): `crt0.s` and `oo2/crt0.s` under `__OOCC_LARGE__` copy RODATA
  and DATA into the data bank, clear BSS there upward (it may start at the bank's first byte, where the small
  model's downward `stz .loword(__BSS_RUN__-1),x` would cross into the bank below), set DBR to the data bank
  before any C runs, export `__oocc_model_large`, and give the heap's bounds as 4-byte pointers. run816's crt0
  reaches `exit_sp` by `f:` (it is entered with the caller's DBR: run816's 0, or the data bank from
  `oocc_restart`), and widens run816's 16-bit `argv` (C4(a) answer 6: run816 unchanged; it writes the low words,
  the strings beside them in `_oocc_argbuf`, in the data bank) into an array of 4-byte pointers built on the stack
  in bank 0, the null pointer last, whose address goes to `main`. The OO-2's `argv` is a 4-byte pointer to one
  4-byte null pointer. A large hello world (printf, `%p`, argv with a space in an argument, `strcpy`, `memcpy`
  to a local, `exit`) runs under run816.
  - **Decided here (the plan said bank 2 for run816 and "the same shape" for the OO-2):** run816's
    `native816-large.cfg` has the program's code in bank 1, the data bank in bank 2 ($020000, 65,535 bytes, so
    from the bank's first byte: OODOS places a data segment at a page or a bank's start), the library's code and
    the images of RODATA and DATA in bank 3, and the heap in bank 4 ($040000-$04FFFE); the stack has all of
    bank 0 above $1000. Bank 2 is in the image as 64 KB of fill (an image is loaded whole from $010000, so bank
    3's part has to land at $030000): an image is about 150 KB. `oo2-large.cfg` keeps `oo2.cfg`'s code banks
    (1 to 3, the library in bank 2) and puts the data bank in bank 4 and the heap in bank 5; the direct page and
    stack stay S1's ($3F00, $7FFF down).
- **3. PDCLib in the large model, so far** (point 7): compiled large, the library warns in one place, the heap's
  `posix_memalign` (point 4's work); fixed so far, each under `__OOCC_LARGE__` so that the small model's code is
  unchanged: `intptr_t` and `uintptr_t` 32 bits (`_PDCLIB_config.h`; PDCLib's static asserts caught it);
  `offsetof` through `unsigned long`, as a pointer converted to `size_t` is warned of (still a constant
  expression); and qsort's (and qsort_s's) stack of 32 pointers, not 64: 64 four-byte pointers put the frame past
  the 255 bytes the native back end reaches from S (a local farther is refused, section 6), and 32 is enough
  where `size_t` is 16 bits (the larger part is stacked, so at most 16 levels of two). The system layer passes
  all 24 bits of a buffer to run816's mailbox; `memcmp`, `setjmp`/`longjmp` and the mailbox's copy (`host.s`)
  take 24-bit pointers through `[r0],y`.
- **4. The far `mem*`, measured** (point 5): `memcpy`, `memmove` and `memset` in the large library are answer
  4 (c), MVN or MVP through a stub built on the stack per call (`string/farmove.inc`). Measured by
  `test/oocc/measure/farmove.sh` (run816's cycles over 2,000 calls of `memcpy(d, a, n)` from C, `-O`, less the
  loop's own 28): the whole call, the caller's argument pushes, JSL and pops included, in cycles:

  | n bytes | (a) data-bank stub | (b) `[dp],y` word loop | (c) as built | (c) tightened |
  |---|---|---|---|---|
  | 1 | 184 | 174 | 218 | 211 |
  | 16 | 289 | 341 | 324 (+12.1%) | 316 (+9.3%) |
  | 256 | 1,969 | 3,101 | 2,004 (+1.8%) | 1,996 (+1.4%) |
  | 4,096 | 28,849 | 47,261 | 28,884 (+0.12%) | 28,876 (+0.09%) |

  Within a bank and across banks the figures are the same, to the cycle. Per byte: 7.0 for every MVN form, 11.5
  for (b). (c) tightened (`farmove_c.s`: the stub MVN and then `JML` back, 7 bytes, so no return frame is pushed
  for it, and it is taken off by one add to S) is 27 cycles a call more than (a), and the instruction counts say
  the same: three constant pushes, the stub's address computed and pushed, RTL into it and the stack put back,
  against (a)'s one store and JSL. Nothing found makes it cheaper: the stub has to be above S while it runs
  (an interrupt pushes below S), so it is entered by RTL to a computed address and taken off afterwards.
  **(c) is not within a few percent of (a) at 16 bytes** (9.3% tightened, 12.1% as built); it is within 3% from
  about 110 bytes, and within 5% from about 55. As the owner's answer 4 and the plan's point 5 require, **this
  went back to the owner before (c) was kept, and the work stopped there** (every copy above was checked correct
  for each variant). Options:
  - (i) keep (c), tightened: 27 cycles a call for being safe in an interrupt handler (the reason for answer
    4 (c): OODOS's drivers may be C, copying in interrupt context);
  - (ii) (a): the fastest from 16 bytes, unsafe if an interrupt handler copies while another copy is under way;
  - (iii) either, with (b)'s loop below about 10 bytes, where it is the fastest of the three (174 at 1 byte):
    it doesn't change the 16-byte figures.

  **Recommended: (i).** The 27 cycles are a fixed cost a call that MVN's 7 a byte outweighs from about 100
  bytes; the compiler's own struct copies are in-line, not calls to `memcpy`, so the calls left are mostly the
  library's buffers and the program's own copies.

  **The owner's answer (2026-12-06):** "i". Kept: (c) tightened, `farmove_c.s`'s form with JML back, 27 cycles a
  call for interrupt safety. The library's `memcpy`, `memmove` and `memset` are now that form (`string/farmove.inc`:
  `STUB op, back` and `LEAVE`), Y set from A on entry; `farmove.sh`'s "lib" column now equals its "c" to the cycle
  (16 bytes 344.2 a call with the loop, 256 bytes 2,023.9, 4,096 bytes 28,903.8).
- **5. The heap** (point 4): `stdlib/heap.c` in the large model keeps a free block's next pointer in 4 bytes, so
  its smallest block is 6 bytes (2 of size, 4 of pointer), and `posix_memalign` takes its offsets through
  `unsigned long`; sizes and offsets stay 16 bits, as a block never leaves the heap's bank. The small model's
  `heap.s` is byte-identical to main's.
- **6. The OO-2** (point 6): `oo2/crt0.s` and `oo2/sys.c` in the large model; `test/oo2/lib.sh` runs every test
  in either model (`OOCC_MODEL=large` links `lib/oo2-large.lib` by `oo2-large.cfg`), console input and `exit`
  from deep among them; all pass in both models, plain and `-O`.
- **7. The suites** (`OOCC_MODEL=large`, in `test/oocc/{run,val,pdclib,ref,misc,diff}.sh` and `test/oo2/lib.sh`;
  small, the default, as before). In the large model, plain and `-O`: `run.sh` 45/0, `ref.sh` 54/0, `misc.sh`
  20/0, `lib.sh` 3/0, `pdclib.sh` plain 150/0; the differential suite agrees on all 2,000 seeds (11.7 s here,
  10.5 s for the small model's). **Not passing, none of them a compiler bug, waiting on the owner:**
  - `val.sh`, 7 plain and 7 with `-O`: three `compare-rev*` programs' code outgrows bank 1 (`rev12`, `rev34`,
    `rev51` plain, `rev34` by 13,405 bytes; `rev32`, `rev34`, `rev51` with `-O`), and four assume the small model:
    `bzero` (`p1 = __AX__` takes only A, so its pointer is in bank 0, 9.5), `pptest3` (a pointer printed with `%d`
    leaves the next argument misaligned: `%s` then reads a pointer to an unmapped bank and `strlen` runs to the
    time limit), `void-size1` (`sizeof` of a list of pointers, 16 not 12), `lib_common_malloc` (`malloc(61000)`
    must fail, but the large heap is a bank of 65,535 bytes).
  - `pdclib.sh -O`: the `fprintf`, `printf`, `vfprintf` and `vprintf` drivers outgrow bank 1 (they fit the small
    model with `-O`).
  - **Proposed:** in `val.sh`, the large model only, skip the code-bank overflows by `BIG` (plain: its `rev31`
    and `rev32` and also `rev12`, `rev34`, `rev51`; with `-O`, where `BIG` is empty: `rev32`, `rev34`, `rev51`) and the
    four small-model assumptions; in `pdclib.sh`, keep the stream drivers out in the large model with `-O` as
    without it in the small model. Or give the large config more code room (bank 1 is the program's only code
    bank under run816; bank 3, the library's, has room).
  - **The owner's answer (2026-12-06):** "a". Skipped in the large model only, each with its reason in the
    script: in `val.sh`, `LARGE_BIG` by the measured overflow of bank 1 (plain: `compare-rev12` 565 bytes,
    `rev34` 13,405, `rev51` 10,864; `-O`: `rev32` 2,714, `rev34` 8,956, `rev51` 6,818) and `LARGE_MODEL`
    (`bzero`, `pptest3`, `void-size1`, `lib_common_malloc`); in `pdclib.sh` with `-O`, `LARGE_BIG` (`fprintf`
    16,825, `printf` 13,723, `vfprintf` 17,377, `vprintf` 16,985). The lists are exact: each listed program is
    still built, and a size skip that links, or a model skip that passes, fails the run ("take it off"); seen to
    fail with `compare-rev31` listed with `-O` (it fits), `add1` listed as a model skip, and `strlen` among
    pdclib's. Programs not listed run as before. Large-model counts: `val.sh` 281 passed, 37 not run plain; 283
    and 35 with `-O`; `pdclib.sh` 150 passed, 11 not run, both ways. Both run in `ci/check.sh` again.
- **8. Tests** (each seen to fail against a scratch copy):
  - `test/oocc/c/farmem.c`: `memcpy`, `memmove`, `memset` between static data, a local, the heap and another
    bank, every pair both ways, lengths 0, 1, 7, 8, 255, 300; overlaps both ways in each place; at a bank's end
    and 65,535 bytes. Fails with the stub's banks swapped (3), MVN for `memmove`'s upward overlap (9), `memset`'s
    count one short (5).
  - `test/oocc/c/heapbank.c`: the heap filled, holed, refilled and freed back to its start, its smallest blocks
    freed and reused, every block in bank 4 short of `$04FFFF`. Fails with `MIN_BLOCK` 4 in the large model
    (13), the heap given its bank's last byte (1: its end wraps), the heap crossing into the next bank (4).
  - `test/oocc/c/mainargs.c` (C1(e2)'s) fails (2) with `argv`'s widened pointers given bank 0.
  - `test/oo2/c/nested.c` with `nested.s`: a `memcpy` in COM1's interrupt handler while `main`'s 24 KB copies
    run (the key oo2run types lands in one). It passes in both models; `lib.sh` also links it, large, with
    `farmove_a.s`'s data-bank stub, and that must fail: it does ("the interrupted copy is wrong from byte
    1607"), as the handler's copy rewrites the stub's banks and MVN reads them again for each byte.
- **9. The gate** (`ci/check.sh`): the large model's `run.sh`, `val.sh`, `pdclib.sh`, `ref.sh`, `misc.sh` and
  `lib.sh`, plain and `-O` (`val.sh` and `pdclib.sh -O` from the owner's "a"), and 500 differential seeds
  (3001-3500, past the small model's: 3.0 s here; 27 s on the x86-64 host, against 89 s for the small model's
  2,000).
- **10. Review fixes** (review of 893295b0a; the owner, "as recommended"):
  - **F1 (major), qsort:** `qsort.c` and `qsort_s.c` compared their two parts' sizes as `ptrdiff_t`, 16 bits, so
    a part over 32,767 bytes compared as negative, the smaller part was stacked, and the stack overran: a
    65,000-byte sort in the large model never finished. They compare as `size_t` now, in both models (the
    owner chose both: the small model had the same comparison); the large model's 32-entry stack is kept, as
    the larger part stacked bounds it at about 14 levels. `test/oocc/c/qsortbig.c`, 16-byte elements in an organ
    pipe with runs of equal keys (65,000 bytes in bank 6 large; 40,000 from the heap small), sorts in about 82
    million cycles, so `run.sh` now takes a test's `cycles: N` comment (10,000,000 otherwise). Seen to fail in
    the large model against the old comparison (a scratch copy of `qsort.c`): it never finishes (254 at 200
    million cycles). The small model's old `qsort` sorts it (its 64 entries hold).
  - **F2 (minor), the heap:** on an empty large heap `_heapmaxavail()` said 65,532, but `malloc` takes at most
    0xFFF0, so `malloc(_heapmaxavail())` was NULL. `Usable` caps at 0xFFF0 in the large model (the small
    model's heap, in bank 0, never reaches it, so its object is unchanged). `_heapmemavail()` is a sum of free
    bytes, not a request, and is unchanged. `heapbank.c` checks `malloc(_heapmaxavail())` on an empty heap:
    failed (14) against the unfixed heap in the large model; its last check now allows for the cap.
  - **F3 (nit), val.sh:** each `LARGE_MODEL` skip records its expected failure in `model_fails` (bzero exit 1,
    pptest3 254, void-size1 1, lib_common_malloc 1 with "malloc (61000) returned something"), and the stale
    check tests both. Seen to fail: bzero recorded as 2, and lib_common_malloc's line changed, each reported.
  - **Not a fix:** PDCLib's `sprintf` writing exactly 32,767 characters drops the last, and 32,768 or more
    writes nothing; in both models, before C4; recorded in `pdclib/README-oocc.md` under known limits.
  - **Small-model identity after the fixes:** of the small library's 175 C objects, only `qsort` and `qsort_s`
    differ from main, as intended (the signed compare made unsigned); the assembly sources, the libraries'
    member order and the 40 linked images are as before.
- **The small model and the 6502 unchanged:** the branch changes nothing in `src/`, the 6502 libraries or cc65's
  own headers. Against main (316c3cfdb), the small library's 175 C objects' assembly is byte-identical, its
  assembly sources emit the same bytes and symbols, both small libraries' members are in the same order, and
  40 run816 test programs link to byte-identical images with main's library and the branch's.

## C4(d): across banks and the trial (the owner's go, 2026-12-06: "go C4(d)")

On branch `feat/c4d-trial`, off main a65605408 (C4(a)-(c) merged). The last unit of C4, carrying out answer 6:
BRIEF's condition, the native suites in both models (done in C4(c)), and **oodos's S1 trial built in the large
model**, byte-identical to the host's, its figures beside vbcc `-O0`'s and the small model's.

**BRIEF's condition, "tests for data across banks".** C4(b) and C4(c) wrote them: `test/oocc/large/` (`farptr.c`,
`farcopy.c`, `bigframe.c`, `volread.c`: globals in the data bank, locals in bank 0, buffers in a third bank) and
`test/oocc/c/` in both models (`farmem.c`, `heapbank.c`, `qsortbig.c`), and the OO-2's `nested.c`. C4(d) lists them
here against the condition and adds what a check finds missing; no duplicate tests.

**The S1 trial, large.**

- `test/oo2/s1.sh` gains the model (e.g. `OOCC_MODEL=large`): liboofs and the trial's shared sources built with
  `--data-model large`, linked with `lib/oo2-large.lib` by a large form of the trial's link layout (the code packed
  across banks by size as now; the data bank the large config's; the RAM device where it is).
- The trial's own glue (`test/oo2/s1/s1.s`, `main816.c`) written for the large model where it takes or returns a data
  pointer. In the large model a C pointer reaches the RAM device directly, so `oo2_farcopy` can become the library's
  `memcpy` there. The small model's glue and build are unchanged.
- It passes only as the small trial does: the harness's checks (back to the monitor, COM1's lines the host's, the
  RAM device the host's, byte for byte).
- **Figures**, both models and vbcc `-O0` (oodos's, as in plans/c3-optimiser.md): liboofs's code, mkfs, a 4 KB
  create (median), a lookup (median), the whole run, the stack. These are records, not gates: the large model is
  expected slower than the small one, and the figures say by how much and where (a profile of the large run, as
  C3's was, if it is far behind vbcc's).
- The gate runs the trial in both models.

**Done (answer 6):** the condition's tests listed; the S1 trial passing in the large model in both gates; the
figures recorded here and in the report to the owner; a fresh adversarial review. Then C4 is closed.

## C4(d) progress

- **1. BRIEF's condition, "tests for data across banks", against the plan** (the design's C4(d) point and the Tests
  section). Every case the plan names has a test; none was missing, so none was added:

  | The plan's case | Where |
  |---|---|
  | globals in the data bank | `large/farptr.c` (bank 2 under run816), `large/farcopy.c`, `c/farmem.c` |
  | locals in bank 0 | `large/farptr.c` 2-14, `large/bigframe.c` (past 255 bytes), `large/farcopy.c`, `c/farmem.c` |
  | the heap in a bank of its own | `c/heapbank.c` (every block in its bank, none at its last byte), `c/farmem.c`, `c/qsortbig.c` |
  | other banks (buffers made from longs) | `large/farptr.c` (bank 3), `large/farcopy.c` (3), `c/farmem.c` (6, 7, 8), `c/qsortbig.c` (6) |
  | pointers to each passed and returned | `large/farptr.c` 3-6 (A and X, and a 4-byte slot) |
  | stored (statics, locals, arrays, structs, ->) | `large/farptr.c` 7-14, 26-28; static initialisers 37, 38, 40 |
  | compared | `large/farptr.c` 15-18 (equal low words in different banks unequal; offset 0 of bank 1 not null), 19 |
  | arithmetic within an object | `large/farptr.c` 19-25, 32-36 (60,000 bytes in bank 3) |
  | copied between | `c/farmem.c` (every pair of places, both ways), `large/farcopy.c` (structs), `oo2/c/nested.c` (in an interrupt) |

  The plan's three must-fail cases: a pointer's bank dropped on a store and `==` on 16 bits are `farptr.c`'s
  (recorded in C4(b)); "a far `memcpy` copying within one bank" had no record, so it was tried: the large `memcpy`
  with the destination's bank given for both (a scratch copy, linked ahead of the library), and `farmem.c` fails
  (3). Its header now says so. The heap is one bank in each large config, so "heap blocks in two other banks" is the
  heap and buffers in banks of their own, as above.
- **2. The large trial** (`test/oo2/s1.sh`, `OOCC_MODEL=large`): every C file with `--data-model large`, `s1.s`
  with `__OOCC_LARGE__`, `lib/oo2-large.lib` by `lib/oo2-large.cfg` (code banks 1-3 as `oo2.cfg`'s, the data bank
  4, the heap 5; the RAM device at banks $10-$1F, where it was). The glue: `main816.c` copies each sector by the
  library's `memcpy` through pointers made from the RAM device's addresses, and `s1.s` leaves `oo2_farcopy` out;
  `s1_putc`, `s1_mark` and `s1_asm_sum` take no data pointer and keep DBR, so they are as they were.
  **The layout's one change:** the large model's code doesn't fit the image oodos's harness takes. With every
  liboofs file linked, banks 1-3 would need 200,169 bytes (the all-files measuring link's total: code 177,526, the library's 6,217, the data's images
  16,314, the startup 112), and `run816.cpp` takes an image of at most $30000 (196,608). So the large build links
  liboofs as a library (`ar65`), only the files the trial calls are in the image and packed (`manifest.c`,
  `single.c` and `types.c` are not, at this pin), and 190,526 bytes fit. liboofs's code is still counted whole.
  oodos is unchanged. The small model links every object as before. **The margin is small** (review F1): bank 3
  ends at $03E83D, 6,082 bytes (about 3%) under the harness's limit, with banks 1 and 2 full to within 224 and
  99 bytes. A larger oofs pin or large-model code growth fails the gate (loudly: the link or the harness's image
  check). The limit is oodos's harness's, not oocc's: the code-splitting unit doesn't lift it; raising it is a
  change to agree with oodos. The large model's static-array indexing (below, the profile) is the obvious
  relief: the next unit.
- **3. It passes:** the image returns to the monitor, COM1's lines are the host's, and the RAM device is the host's
  byte for byte. The small model's image is byte for byte main's (sha256 199fbdea...), its figures as C3(e)'s.
- **4. The figures** (kit 0.9, `-O`; vbcc `-O0`'s from plans/c3-optimiser.md, its own large data model):

  | | vbcc `-O0` | oocc small | oocc large | large against vbcc | against small |
  |---|---|---|---|---|---|
  | liboofs's code (bytes) | 123,749 | 119,171 | 171,566 | +38.6% | +44.0% |
  | mkfs (cycles) | 2,987,480 | 2,843,125 | 3,290,066 | +10.1% | +15.7% |
  | a 4 KB create (median) | 5,431,967 | 5,321,742 | 7,230,644 | +33.1% | +35.9% |
  | a lookup (median) | 184,967 | 172,908 | 225,570 | +22.0% | +30.5% |
  | the whole run | 680 M | 674 M | 912 M | +34.1% | +35.3% |
  | the stack (bytes) | 581 | 430 | 531 | -8.6% | +23.5% |

  **The profile** (the create and the whole run are over 25% behind vbcc's): both models' images run as the harness
  runs them, the program counter read every 1,000 cycles and mapped by ld65's map (scratch). The large run is 238 M
  cycles longer; by function (a static function counted with the export before it):

  | | small | large | more |
  |---|---|---|---|
  | `oofs_crc32c` (`bytes.c`, the log's CRC, a table of 256 longs) | 280 M | 409 M | 129 M |
  | `oofs_crc32` (`bytes.c`) | 57 M | 78 M | 21 M |
  | `oofs_get16le` (`bytes.c`) | 15 M | 36 M | 21 M |
  | `oofs_nd_off`, `oofs_bt_read` (`node.c`, `btree.c`) | 37 M | 61 M | 24 M |
  | the RAM device's copy (the MVN stub in bank 0: the data, the stack) | 107 M | 112 M | 5 M |
  | `log.c`, `node.c`, `btree.c` in all | 162 M | 211 M | 49 M |

  `bytes.c` is 59% of the large run and three quarters of what it adds. Its loop shows why: a static table indexed
  by a variable, `crcc_table[i]`, is reached in the small model by `lda a:_crcc_table,y`; in the large one the
  index is made a long, shifted in `r1`, added to the table's 24-bit address and the result read twice by `[r0],y`,
  though 9.4 allows `a:` through DBR for static data reached by name. Each byte read through `p++` is a 24-bit step
  and a store of the pointer to `r0` before `[r0],y`. Not optimised here: a later unit's.
- **5. The gate** runs the trial in both models: `step env OOCC_MODEL=large sh test/oo2/s1.sh bin` beside the large
  model's suites (once: `s1.sh` always compiles with `-O`).

## Next: a file's code across banks (the owner, 2026-12-06: "after C4(d)")

A unit of its own after C4(d), to be planned then: the compiler starts a new code segment (`CODE2`, `CODE3` ...)
between functions when one file's code nears a bank, and the default link configs give each a bank, so that no
single source file is limited to 64 KB of code (a function still is: the 65816's program counter doesn't cross a
bank). Today only generated stress tests (`compare-rev`) and PDCLib's printf test drivers reach it; real programs
place their files across banks by `--code-name`, as the S1 trial does. It lifts C1(e)'s question 9 and C4(c)'s
size skips.

### The owner's answers on the C4(d) review (2026-12-06)

"as recommended"

- F1 and F2 documented in progress item 2 (the margin under the harness's limit; where 200,169 comes from); F3
  fixed in `test/oo2/s1.sh`'s header (the skipped files named as at this pin).
- Linking liboofs as a library in the large trial: kept.
- **The next unit is the large model's indexing of static arrays by a computed value** (the profile's cause:
  `crcc_table[...]` through a 24-bit address and `[r0],y`, where 9.4 allows `a:` through DBR), before the
  code-splitting unit, which follows it.

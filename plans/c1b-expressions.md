# C1(b): 16-bit expressions — plan

Unit C1(b) of plans/c1-codegen.md: `char`, `int` and pointer arithmetic, compares, branches, loops, globals and
statics, arrays and structs, in the native 65816 back end, to spec/abi-65816.md (unchanged by this unit).

**Done when** (plans/c1-codegen.md): the `test/val` programs that use only these pass in run816, beside the 6502
runs that keep passing; plus `test/oocc/c` tests for each feature. Tier `undeployed`, class `behaviour`: one
gate at the branch's end on arm64 and x86-64, one review round.

## What was found before planning (2026-12-04)

- **`test/val` has 327 programs; 33 use no C library** (no `printf`, `puts`, `malloc`, string functions,
  `assert`, `exit` or `#include`). Most of the others print only to report a failure, but they still need
  `printf`, which is C1(e).
- **Of the 33, natively today:** 8 pass already (`bug1357-pp`, `bug1853-inline-asm`, `bug2231`, `bug2520`,
  `bug2523`, `ppshift`, `pr1833`, `pragmas`: mostly front-end tests whose `main` returns 0). 3 fail only for want
  of data segments in run816's config (`bug1143warn`, `bug2020-ok`, `void-size1`). The rest stop on, by how often:
  globals and statics; compares and conditional jumps; stores through pointers and addresses as values;
  `+=` on locals and statics; `++`/`--` inside expressions; subtraction, xor, modulo; `char`/`int` conversions.
- **Not C1(b)'s, among the 33:** `computedgoto` (GNU computed goto), `trampoline` (wrapped calls) and
  `jmp-callax` (6502 assembly) are 6502-specific; `float-const-convert` and parts of others need `long`
  arithmetic (C1(c)); `switch` and calls through pointers are C1(d).
- **crt0 copies no data yet** (C0's F9): globals need `DATA` copied from the image into bank 0, `BSS` cleared, and
  `RODATA` (string literals, `const` tables) in bank 0 too, since a 16-bit data pointer reaches only bank 0
  (spec section 2).

## The work

| Part | What | Tested by |
|---|---|---|
| 1. Data in bank 0 | run816's ld65 config gets `RODATA`, `DATA` (loaded in bank 1, run in bank 0) and `BSS` in bank 0; crt0 copies `RODATA` and `DATA` with `MVN` and clears `BSS`; `g_getstatic`, `g_putstatic`, addresses of globals and string literals as values | globals initialised and not, statics, a string literal read by index |
| 2. Pointers | `g_getind`, `g_putind` (through `r0` on the direct page, `(r0),y`), `g_leasp` and `g_addaddr_local` (a local's address: `TSC`, `CLC`, `ADC #n`), `g_addaddr_static`, `g_addlocal`, `g_addstatic` | pointers to locals and globals, `char` and `int` through pointers, pointer arithmetic, arrays of `int` and of structs |
| 3. Arithmetic | `sub`, `rsub`, `and`, `or`, `xor`, `asl`, `asr` (shifts by a constant inline, by a variable in a loop), `neg`, `com`, `bneg`, `inc`, `dec`, `+=`/`-=` on locals, statics and through pointers; 16-bit `mul`, `div`, `mod` by runtime helpers in assembly (question 2) | each operator, signed and unsigned, with values at the edges (0, 1, −1, `0x7FFF`, `0x8000`, `0xFFFF`) |
| 4. Compares and branches | `g_cmp`, `g_test`, `g_eq` … `g_ge`, signed and unsigned, `char` and `int`, and the conditional jumps; `if`, `while`, `do`, `for`, `&&`, `||`, `?:`, `break`, `continue`, `goto` | each compare at the signed/unsigned boundary (`0x7FFF` against `0x8000`), loops that count down through 0 (S1's `int`/`uint16_t` loop) |
| 5. Conversions and the rest | `char`↔`int` casts (`g_typecast`, `g_regint`, `g_tosint`), `++`/`--` inside expressions (the deferred operations, saving A natively), `g_save`/`g_restore`/`g_swap`, struct copy and initialised local arrays (`g_initauto`) | the conversions both ways, `a[i++] = b[j--]`, struct assignment |
| 6. `test/val` | `test/oocc/val.sh`: the chosen `test/val` programs compiled natively and run, expecting 0; in `ci/check.sh` | the list (question 3) |

Each part is committed as it passes its tests. Every code path still not built keeps stopping with "can't
compile yet".

## Risks

- **8-bit `char` in a 16-bit accumulator.** A `char` load is extended to 16 bits, so compares and arithmetic
  work on 16 bits; stores are 8-bit with `SEP`. A store or compare done in the wrong width is the likeliest bug:
  the tests use values whose high byte differs from the extension (`0x80` to `0xFF` as `unsigned char` and
  `signed char`).
- **Flags after a compare.** cc65's 6502 code generator leaves a boolean in A/X and the Z flag set for the
  conditional jump; the native code generator must do the same with 16-bit compares, and signed compares need
  the V flag (`BVC`/`EOR #$8000`).
- **The front end assumes 6502 code in a few more places than C1(a) found** (the reviewer listed none left
  unguarded, but parts 3 and 5 build the paths that were stopped). Each new path gets a test.

## Questions for the owner (2026-12-04)

1. **Where the native runtime lives** (crt0 and the helpers for multiply, divide and modulo). Options: (a) under
   `test/oocc/run816/` beside crt0 for now, moved into a proper library when C1(e) builds the C library; (b) a
   new library built by `make lib` now. **Recommended: (a).** C1(e) decides the library's shape (compiled by
   oocc, question 2 of the C1 plan); building a library target now would be redone then.
2. **16-bit multiply, divide and modulo in C1(b)**, with 32-bit in C1(c)? `int` arithmetic is C1(b)'s, and array
   indexing by a struct's size multiplies. **Recommended: yes**, as small assembly helpers to this convention.
3. **C1(b)'s `test/val` list:** the library-free programs that need nothing of C1(c), (d) or (e) and nothing
   6502-specific, fixed in this file after the first pass, about 25 of the 33. The rest of `test/val` waits for
   C1(e)'s `printf`. **Recommended: yes**; a program that turns out to need a later unit is moved to that unit's
   list with the reason, not left failing.

The answers are recorded verbatim below before code.

## The owner's answers (2026-12-04)

> as recommended

1. The native runtime (crt0, the multiply and divide helpers) stays under `test/oocc/run816/` until C1(e).
2. 16-bit multiply, divide and modulo are C1(b)'s, as assembly helpers; 32-bit are C1(c)'s.
3. C1(b)'s `test/val` list is the library-free programs needing nothing of C1(c), (d), (e) or the 6502, fixed
   here after the first pass; one that needs a later unit moves to that unit's list with the reason.

## C1(b)'s `test/val` list, after the first pass (2026-12-04)

27 of the 33 library-free programs pass natively and are run by `test/oocc/val.sh` in `ci/check.sh`: `binlit`,
`bss-name-decl`, `bug1143warn`, `bug1221`, `bug1263`, `bug1320`, `bug1357-pp`, `bug1437`, `bug1438`,
`bug1853-inline-asm`, `bug2020-ok`, `bug2231`, `bug2357`, `bug2520`, `bug2523`, `decl-extern-shadow`,
`decl-static-extern`, `decl-static-fwd`, `float-const-convert`, `postincdec`, `ppshift`, `pr1423`, `pr1425`,
`pr1833`, `pragmas`, `struct-by-value`, `void-size1`.

The other six, by the unit they need:

| Program | Needs | Unit |
|---|---|---|
| `bug1431` | `long` modulo | C1(c) |
| `cc65150311` | a function's address (ld65 stops it with a range error, as built) | C1(d) |
| `computedgoto` | GNU computed goto | 6502-specific; not planned |
| `trampoline` | wrapped calls | 6502-specific; not planned |
| `jmp-callax` | 6502 assembly (`callax`) | 6502-specific; not planned |
| `bss-name` | a C variable in `ZEROPAGE`, its address below `$100` | none: left out of the native list for good (the owner, below). Natively the direct page is D-relative and the convention keeps it all for the pseudo-registers (section 5) |

### The owner's answer on `bss-name` (2026-12-04)

Asked: leave `bss-name` out of the native list for good, rather than give C variables part of the direct page.

> as recommended

## Review round 1 (2026-12-04)

A fresh read-only reviewer, on c53b02c1b. The owner's dispositions: "as recommended".

| # | Kind | Finding | Disposition |
|---|---|---|---|
| F1 | critical · real | `gc++`/`gc--` on a global or static char used cc65's 6502 shortcut, a bare `inc`/`dec`: 16-bit natively, it changed the next byte | fixed: the shortcut is 6502-only (expr.c) |
| F2 | major · real | the value of a compound assignment to a char wasn't cut to 8 bits (`r = (c *= 2)` gave 400) | fixed: a kept char is extended again after its 8-bit store (putlocal, putstatic, putind) |
| F3 | minor · real | a fixed address below `$100` assembled as direct page, which is D-relative | fixed: globals' and statics' operands are forced absolute (`a:`) |
| F4 | minor · real | a char load reads two bytes; reading the byte after an I/O register can have side effects on real hardware | accepted: a C1 restriction, below |
| F5 | minor · guard | the tests missed F1-F3, and `bss.c` couldn't see a clear starting a byte low | fixed: `test/oocc/c/charops.c`; `bss.c`'s last DATA bytes are nonzero |
| F6 | nit · contrived | chars are sometimes extended twice | accepted: an optimiser matter |

Each fix was undone in turn and `charops.c` failed (exits 1, 6 and 12); a BSS clear starting a byte low fails
`bss.c` and `charops.c`.

**A C1 restriction (F4):** the native back end reads a `char` as 16 bits and keeps the low byte, so reading a
`char` also reads the byte after it. Memory is unaffected; a memory-mapped I/O register whose read has a side
effect (a joypad shift register, a read-to-clear status) is not. Byte-sized loads, at least for `volatile`, come
with the target work.

**The gate after the fixes:** `ci/check.sh` passed at 8be1e1d47 on aarch64 and x86_64 (the 6502 suites, 18 native
tests, 27 `test/val` programs natively). C1(b) is ready to merge on the owner's word.

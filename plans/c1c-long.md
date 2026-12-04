# C1(c): 32-bit `long` — plan

Unit C1(c) of plans/c1-codegen.md: 32-bit `long` in the native 65816 back end and its runtime helpers (multiply,
divide, modulo, shifts, compares), to spec/abi-65816.md (unchanged by this unit).

**Done when** (plans/c1-codegen.md): S1's regressions pass natively (BRIEF.md): 32-bit `~` and negation; masking a
32-bit value to a byte; unsigned 32-bit constant compares at and above `0x80000000`; a loop mixing `int` with
`uint16_t`. Plus `test/oocc/c` tests for each operation, `bug1431` joins the native `test/val` list, and
everything C1(b) runs keeps passing. Tier `undeployed`, class `behaviour`: one gate at the end on arm64 and x86-64,
one review round.

## What was found before planning (2026-12-04)

- **Already built for `long` in C1(a) and (b):** constants, locals, globals, access through pointers, pushes,
  arguments and results (A low word, X high), `g_save`/`g_restore`, `g_swap`, `CF_TEST` loads.
- **Still stopping with "can't compile yet":** `+`, `-`, `&`, `|`, `^`, shifts, `*`, `/`, `%`, negation, `~`, `!`,
  compares, `++`/`--`, `+=`/`-=` (locals, statics, through pointers), and conversions to `long` (`g_reglong`,
  `g_toslong`) and from it on the stack (`g_tosint`).
- **Library-free `test/val` programs needing `long`:** only `bug1431` (C1(b)'s list). Most `test/val` programs that
  use `long` also call `printf`, so they wait for C1(e).
- **Bit-fields** (`g_testbitfield`, `g_extractbitfield`) also still stop, and no C1 unit names them (question 1).
- **Left from C1(a)'s review (F3):** no test checks that a caller extends a `char` argument in a stacked slot.

## The work

| Part | What | Tested by |
|---|---|---|
| 1. Conversions | `g_reglong` (char and int to long: X = 0 or the sign), `g_toslong`, `g_tosint` | each conversion signed and unsigned at the edges (`-1`, `0x7FFF`, `0x8000`, `0xFFFF`) |
| 2. Inline arithmetic | `+`, `-`, `&`, `|`, `^`, `-x`, `~x`, `!x`, `++`/`--`, `+=`/`-=`: the left operand on the stack or a constant, the right in A/X, carried from the low word to the high | each with values whose carry or borrow crosses the words (`0x0000FFFF + 1`, `0x00010000 - 1`) |
| 3. Compares | `==` … `>=` signed and unsigned: the high words decide, the low words only when the high are equal (unsigned) | a table across `0`, `1`, `-1`, `0x7FFFFFFF`, `0x80000000`, `0xFFFFFFFF` and values differing only in the low word |
| 4. Shifts | by a constant inline (`asl`/`rol` pairs, or a word move for 16 and over), by a variable in a loop; arithmetic right shifts keep the sign | counts 0, 1, 15, 16, 17, 31 |
| 5. Multiply, divide, modulo | 32-bit helpers in `rt816.s` beside the 16-bit ones (the C1(b) answer: the runtime stays there until C1(e)): left in A/X, right in `r0`, result in A/X | the edges, both signs, divisor 1 and larger than the dividend |
| 6. Bit-fields (question 1) | `g_testbitfield`, `g_extractbitfield` | fields signed and unsigned, across a byte boundary, in `char`, `int` and `long` units |
| 7. S1's regressions and the leftovers | one test per S1 finding; a `char` passed in a stacked slot is extended by the caller; `bug1431` in `test/oocc/val.sh` | as named |

Each part is committed when its tests pass. `long long` and `float` stay out: cc65 has neither as an arithmetic
type.

## Risks

- **The carry between the words.** Each operation is two 16-bit ones; an instruction between them that touches C
  (a `TAX`/`TAY` doesn't, a `CMP` does) breaks the carry. The tests use values whose carry crosses the words.
- **Signed compares:** only the high word's compare is signed. Doing the low word signed too is the classic bug.
- **A long left operand on the stack:** 4 bytes at `1,s`–`4,s`, low word first; popping it in the wrong order swaps
  the words and passes any test whose words are equal, so the tests use unequal words.

## Questions for the owner (2026-12-04)

1. **Bit-fields in C1(c)?** No C1 unit names them, and C1(e)'s `test/val` will need them. Extracting and testing
   a field is shifts and masks of 16 or 32 bits, which this unit builds. **Recommended: yes, in C1(c).**
2. **A table-driven test for the 32-bit operations:** a small generator (`test/oocc/gen/long_table.py`) writes a
   C test whose expected values Python computes, for every operator over a set of edge values. The generated `.c`
   file is committed, so the gate needs no Python; the generator is rerun by hand when the set changes.
   **Recommended: yes.** Hand-written expected values for a few hundred pairs would be where the mistakes are.

The answers are recorded verbatim below before code.

## The owner's answers (2026-12-04)

> as recommended

1. Bit-fields are C1(c)'s (part 6).
2. The 32-bit operations get a table-driven test from `test/oocc/gen/long_table.py`; the generated `.c` is committed.

## Progress (2026-12-04)

Parts 1-7 are built. `test/oocc/c` gains `longtable.c` (generated: every binary operator over 14 edge values,
shifts by 9 counts both as variables and constants, the operators against 9 constants, unary operators and
conversions), `s1regress.c`, `longops.c` and `bitfields.c`; `bug1431` joins `test/oocc/val.sh` (28 programs).
Bit-fields are shift, mask and `(x ^ m) - m`, built from the operators, not the 6502's byte-by-byte code.

Shown to fail with the thing they guard broken: a carry dropped between the words (`longtable`, `longops`,
`s1regress`), an unsigned compare that ignores the high words (`longtable`, `s1regress`), a conversion to long on
the stack that never sign-extends (`longops` 20), one to int that keeps the high word (`longops` 22), and a
corrupted expected value in the table.

The hand-written tests were also run on the 6502 (sim65) to check their expected values. Two differ, neither in
the native code:
- `longops` 17-18 read a `char` argument's whole stack slot: the native convention, not C (noted in the test).
- `charops` 9, `r = (s *= 2)` with `signed char s = 100`: upstream cc65's 6502 code gives 200; C gives the value
  stored, -56, which the native code gives. An upstream 6502 bug.

The owner, on that bug (2026-12-04):

> leave the 6502 bug as upstream has it, just make a note of it in our fork.

Noted in `UPSTREAM-BUGS.md`, at the root, the fork's list of upstream bugs left as they are.

## Review round 1 (2026-12-04)

A fresh read-only reviewer, on 274f2e056. It built its programs both natively and with upstream's 6502 back end
(sim65) and compared: the carry, compares, shifts, mixed types, the helpers, bit-fields, `+=` and `++` all matched.
The owner asked first whether anyone upstream reports or defends the bugs: no one defends either; F1 is a gap
left by upstream's fix for cc65 #3010 (in oocc), and neither is reported upstream. The owner's dispositions: "as
recommended".

| # | Kind | Finding | Disposition |
|---|---|---|---|
| F1 | major · real | a `long` constant plus a `char` local or static (constant first) was added in 16 bits; upstream's 6502 does the same | fixed natively: `parseadd`'s shortcut is skipped natively when the constant is `long`; the 6502 side in `UPSTREAM-BUGS.md`; `longops.c` 23-26 |
| F2 | minor · real | Log2 widened to 31 reached the 16-bit multiply and divide: `int /= 0x20000L` no longer assembled | fixed: Log2 takes the operation's width; `muldiv.c` builds the case |
| F3 | nit | the long branches of `addlocal`/`addstatic` and `LongAddVar` were unreachable; `LongArith`'s `Carry` unused | fixed: removed; the branches stop with "can't compile yet" |
| F4 | nit | a signed `long` / 2^k and any `long` % 2^k go through the helper | accepted: for an optimisation unit |

Each fix undone fails its test: F1 `longops` 23, F2 `muldiv` (the range error).

**Found while fixing F2:** `int i; i /= 0x20000L` is handed to the code generator as an `int` division by a
constant that doesn't fit an `int`. C gives 0; the 6502 and the native code didn't. Asked: (a) fix it natively,
dividing in the wider type, or (b) leave it noted on both. The owner:

> a, then merge C1(c)

Fixed in `OpAssignArithmetic`: natively, `/=` and `%=` by a constant whose type is wider than the target's convert
the target and divide in the wider type (this also covers `c /= 300` on a `char`). `muldiv.c` 17 checks seven
cases and fails with the fix undone; the 6502 stays as upstream has it (`UPSTREAM-BUGS.md`).

**The gate after the fixes:** `ci/check.sh` passed at afe6ff892 on aarch64 and x86_64 (the 6502 suites, 22 native
tests, 28 `test/val` programs natively). Merged on the owner's word: "a, then merge C1(c)".

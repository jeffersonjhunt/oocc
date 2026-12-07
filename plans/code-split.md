# The code split: one source file's code across banks — plan

The owner's go, 2026-12-07: "go code split". This is the unit ordered after C6 (plans/c4-large-data.md, "Next: a
file's code across banks"; plans/c6-oodos-programs.md). Tier `undeployed`, class `behaviour`: one branch
(`feat/code-split`), both gates, one adversarial review.

## Why

A function must lie within one bank, because the 65816's program counter wraps within its bank (spec 2). A file's
code need not. Today, though, ld65 places each named segment in one memory area, and the compiler puts all of a
file's code in one segment, `CODE` or whatever `--code-name` says. So one source file holds at most a bank of code,
up to 64 KB, less whatever shares that bank.

What this keeps out today:

- **test/val:**
  - `compare-rev31` and `compare-rev32`, unoptimised, in the small model;
  - `compare-rev12`, unoptimised, and `compare-rev32` with `-O`, in the large model (`LARGE_BIG`).
- **PDCLib's stream drivers** (`fprintf`, `printf`, `vfprintf`, `vprintf`): in the large model with `-O` they
  overflow their bank by 13.7 to 17.4 KB (test/oocc/pdclib.sh).
- **OODOS programs:** `cfg/oodos.cfg` gives a program's own code one memory area, `CODE`, up to 64 KB. The sum of
  all its files must fit there, beside crt0's `STARTUP`. Today the only way past that is a hand-made config.

Calls are already `JSL` to a 24-bit address and returns `RTL` (spec 2), and function pointers are 24 bits. Switches
are compare chains, not jump tables (n816_switch). So nothing in the generated code assumes that two functions
share a bank. The split changes where code goes, not what it does, and costs no cycles.

## The work

1. **The compiler splits between functions** (native targets only; the 6502's output is unchanged).
   - The compiler counts each function's code as an upper bound of its assembled size, after the optimiser:
     - 16-bit immediates count at their longest;
     - long branches (`jeq` and the rest) count at their longest;
     - an inline `asm` line counts at the longest instruction.
   - When the next function would take the current code segment past the limit (question 2), that function and
     those after it go in the next segment (question 3 names it).
   - A single function larger than the limit is a compile-time error that names it, not a link-time range error.
   - This also applies within a `#pragma code-name` region: each named segment has its own count.
2. **The default link configs give each code segment a bank** (question 4).
   - `native.cfg` and `native-large.cfg` (run816), `oo2.cfg` and `oo2-large.cfg`, and `cfg/oodos.cfg`.
   - The new segments are `optional`, so a program that doesn't need them is linked as today.
   - Under OODOS, each becomes a `.816` segment of its own. o816 already leaves an empty memory area out, and its
     limit is 16 segments.
3. **The skip lists:** the entries above come off, and those programs run in the gate:
   - `BIG` and `LARGE_BIG` in test/oocc/val.sh;
   - `LARGE_BIG` in test/oocc/pdclib.sh.
4. **Docs:**
   - spec 2: "one object file's code may be in a different bank from the next" becomes "one file's code may span
     banks, split between functions".
   - doc/oodos.md: a program's code limit.
   - The cc65 option, in doc/ and `--help`.

## Tests

- **A generated program** whose one file has more code than a bank. In it:
  - calls cross the split both ways;
  - a `static` function is called from the other side of the split;
  - a function pointer is taken on one side and called from the other;
  - a call goes through a pointer stored in a static table.

  It is checked in both models, plain and `-O`. It is seen to fail against these broken compilers:
  - one that splits with an estimate that is too low, which ld65 must refuse;
  - one that puts every piece in one segment, which overflows.
- **The size bound is checked against the assembler.** For every function in test/val and test/oocc/c, the
  compiler's count must be at least the assembled size. This is checked once, in a test that reads ld65's map or
  od65's sizes, so an estimate that undercounts shows before a program fails to link.
- **A single function over the limit** gets the compile-time message: a test in test/oocc/err.
- **The skipped programs above** run and pass in both models.
- **An OODOS program with more code than a bank** is built by `cl65 -t oodos` and run on the card by
  test/oodos/run.sh. Its `.816` has more than one code segment, and it gives the host's answer.
- **The 6502's output is unchanged,** and native output is unchanged for every file under the limit: the assembly
  for test/oocc/c and test/val is identical to main's except in the files that are split.

## Figures

No speed figures, since the split changes no instruction. Recorded:

- each formerly skipped program's code size and how many segments it takes;
- how close the upper bound is to the assembled size, as a median and the worst case.

## Not this unit

- **Packing many files across banks automatically.** The S1 trial's `--code-name` packing by size (test/oo2/s1.sh)
  stays. See question 1.
- A function larger than a bank, which the 65816 can't run.
- Static data past 64 KB.

## Questions for the owner

1. **Scope: one file, or a whole program?**
   - (a) **One file, as you described.** The compiler splits a file's code into `CODE`, `CODE2`, …, and the
     configs give each a bank. This lifts the per-file limit.
     - Two files whose code together passes a bank still need `--code-name` to place them apart, as the S1 trial
       does now. Each file's `CODE` lands in the same bank, and ld65 can't split a segment.
     - An OODOS program of several files, together more than 64 KB, needs the same.
   - (b) (a), plus **ld65 learning to pack.** A code segment may name several memory areas, and ld65 places each
     object file's piece in the first one with room. Any program then links with no `--code-name` at all, and the
     S1 trial's hand packing goes away.
     - This is a real ld65 change: today ld65 joins every module's `CODE` into one segment before placing it.

   **Recommended: (a) now, (b) as its own unit after this one, if you want it.**
   - (a) is what was ordered, and it's small and contained.
   - (b) is what makes "more than 64 KB of code" work for an ordinary multi-file OODOS program without a hand-made
     config. That matters before oocc can replace vbcc for large programs, but it's a linker design of its own and
     deserves its own plan.
2. **Where the compiler splits.**
   - A bank holds 65,536 bytes, but `CODE` shares its bank with crt0's `STARTUP` in every config, and with every
     other file's `CODE`. The compiler can't know how much of the bank those take.
   - **Recommended:** split at 60 KB by default. This leaves 4 KB for `STARTUP` and small files sharing the first
     bank. A new option, `--code-bank-limit N`, changes it, and `0` turns splitting off.
   - Every later segment (`CODE2`, …) has a bank of its own, so the limit there is the same 60 KB. Using the whole
     bank there would be a refinement nobody needs yet.
3. **What the next segments are called.**
   - **Recommended:** if the current name ends in a digit, count on from it; otherwise append `2`. So `CODE` goes
     to `CODE2`, `CODE3`, …, and a file placed in `CODE2` by `--code-name` (as the S1 trial and oo2.cfg do) goes to
     `CODE3`. `LIBCODE` goes to `LIBCODE2`.
   - This keeps oo2.cfg's existing names meaning what they mean now. A name that ends in a digit for another
     reason continues the count too; the docs say so.
4. **How many code banks the default configs give.**
   - run816 has RAM in banks 1–15, and OODOS's `.816` takes at most 16 segments.
   - **Recommended:** `CODE` up to `CODE4`, and `LIBCODE` up to `LIBCODE2`, each `optional` and in its own bank,
     in every native config.
     - That gives a single file up to about 240 KB of code, which is ample: the biggest test file is about 91 KB
       unoptimised.
     - Under OODOS the loader places them, so nothing is reserved that isn't used.
   - oodos's harness's $30000 image limit applies to the S1 trial only, and this unit doesn't touch it.
5. **The OODOS end-to-end test.** Is one program with more code than a bank, built by `cl65 -t oodos` and run on
   the 2.2 card, enough?
   - **Recommended: yes.** It is the case that shows the loader places and relocates several code segments, and it
     costs one more program on the card.

Say "as recommended", or answer by number. The answers are recorded below, verbatim, before any code.

## The owner's answers (2026-12-07)

"as recommended"

1. (a): one file's code split across banks, in this unit. ld65 packing many files across banks is its own unit
   afterwards, if the owner wants it.
2. Split at 60 KB by default; `--code-bank-limit N` changes it, `0` turns splitting off.
3. A name ending in a digit counts on from it, otherwise `2` is appended (`CODE` → `CODE2`; `CODE2` → `CODE3`;
   `LIBCODE` → `LIBCODE2`).
4. `CODE` to `CODE4` and `LIBCODE` to `LIBCODE2`, each `optional` and in its own bank, in every native config.
5. One OODOS program with more code than a bank, built by `cl65 -t oodos` and run on the 2.2 card.

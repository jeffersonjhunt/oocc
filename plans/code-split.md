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

## Progress

Built on `feat/code-split` (2026-12-07).

- **The compiler** (`src/cc65/compile.c` SplitCode, `codeseg.c` CS_SizeBound). After the optimiser, in the order the
  functions are written, each is counted; one that would take its segment past `--code-bank-limit` (61,440 by
  default, 0 is off, at most 65,536) goes in the next segment with those after it. Counts are kept per segment
  name, so `#pragma code-name` and `--code-name` segments split as CODE does, and a split that runs into a name
  given explicitly takes that segment's bytes into account. A function over the limit is an error on its first
  line, naming it, and natively no `.s` is written. `-v -v` prints each function's count and segment. cl65 passes
  the option. The 6502's path doesn't run any of it.
- **The count.** `GetInsnSize` for each instruction, as the opcode and addressing mode give it: a 16-bit immediate
  counts 3 (an 8-bit one after SEP, 2 bytes, is over-counted), long addressing 4, `jeq` and the other long branch
  macros 5. An entry from an inline asm line counts at least 4, since the assembler chooses its operand's address
  size. No undercount was found, so the counting wasn't changed (below).
- **ld65: `fillgap`**, a change the plan didn't foresee. A flat image (run816, the OO-2) puts a bank's bytes at its
  address only if every bank before it in the file is filled, and `fill = yes` always fills. With it, every native
  image would have grown by several banks, and oo2-large's would have passed the S1 harness's $30000 bytes (S1
  large's image is 177,981 bytes today), since the new banks lie past the data bank and the heap. `fillgap = yes`
  fills an area only if a later area of the same file puts bytes in the file; it is resolved before placement by
  setting MF_FILL. A program without the new segments links to the same image, byte for byte (checked for all four
  run816 and OO-2 configs; test/oocc/split.sh checks the image ends in the library's bank).
- **The configs.** native.cfg: CODE2–CODE4 in banks 3–5, LIBCODE2 in bank 6. native-large.cfg: CODE2–CODE4 in banks
  5–7 and LIBCODE2 in bank 8, past DBANK (bank 2) and HEAP (bank 4); bank 4's place in the image is fill, loaded
  before crt0 runs. oo2.cfg and oo2-large.cfg keep CODE2 (bank 2, after the library) and CODE3 (bank 3), which S1's
  packing uses; CODE4 and LIBCODE2 are in banks 4 and 5 (small), or 6 and 7 past DBANK (4) and HEAP (5) (large).
  So on the OO-2 configs a split's CODE2 shares bank 2 with the library and the data's image, and a big second
  piece may not fit there: a limit of the existing meaning kept, not of the split. oodos.cfg: four more memory
  areas, each a `.816` segment when used (seven at most, of 16).
- **The skip lists.** val.sh's BIG and LARGE_BIG, and the stale check's `size` kind (and suites.sh's handling of
  it), are gone; compare-rev12, -rev31 and -rev32 run and pass in both models, plain and -O, under run816, and
  under OODOS (suites.sh, large -O). **pdclib.sh's LARGE_BIG could not come off:** the stream drivers' (fprintf,
  printf, vfprintf, vprintf) `main()` is one function, with all of printf_testcases.h, larger than a bank: up to
  about 69.8 KB unoptimised and 83.2 KB with -O in the large model, by the count. A function can't be split ("Not
  this unit"). They joined STREAMS, whose entries are now each checked to be refused by the compiler's "more than
  the code bank limit"; with -O in the small model main() is up to 57.9 KB, and they run, as before.
- **Tests.** test/oocc/split.sh generates one file of about 140 KB of code (three segments in all four builds) with
  the cross-split cases, checks the segments, and compares its output with gcc's; in ci/check.sh in both models,
  plain and -O. test/oocc/err/bigfunc.c, in run.sh: the error on the marked line, no output, and it compiles with
  `--code-bank-limit 0`. test/oodos/run.sh: SPLIT.816, the same program by `cl65 -t oodos -O`, has four code
  segments (three of its own and LIBCODE) and prints the host's output.
- **Against broken compilers** (each in the worktree, put back and rebuilt after): a count of three quarters of the
  bound: ld65 refused split.sh's program in all four builds, "Segment 'CODE' overflows memory area 'BANK1'" by 12,170
  to 12,685 bytes. No split at all: refused in all four, overflowing by 60,265 to 77,532 bytes.
- **The bound against the assembler**, run once (not in the gate): every function of test/val and test/oocc/c,
  native in both models, plain and -O, 7,572 functions. The compiler's count (`-v -v`) against the assembled size,
  from labels put around each function's code in the `.s` and ca65's `.out` of their difference. No function's
  count is below its size. The slack: median 1 byte (0.14%), 90th percentile 5.5%, worst 7,968 bytes (test/oocc/c
  longconst.c's main, 58,346 counted against 50,378 assembled: its long branches are mostly short); 3.4% over all
  the code.
- **`-g`.** compare-rev31 split, built with -g and linked with `--dbgfile`, runs; a CODE2 function's scope and span
  are in CODE2's segment in the debug file.
- **Unchanged output.** test/val and test/oocc/c compiled by main's cc65 and this one: the 6502's (sim6502, plain and
  -Osir) identical; native identical except the files that split: compare-rev12, -rev31 and -rev32 (small plain;
  large plain and -O), compare-rev32 (small -O), compare-rev34 (large plain). Each differs only in its `.segment`
  lines, CODE to CODE2.

### Figures

The formerly skipped programs, their code (od65's segment sizes) and segments, in the builds they were skipped in:

| program | build | code | segments |
|---|---|---|---|
| compare-rev31 | small, plain | 65,936 (57,063 + 8,873) | 2 |
| compare-rev32 | small, plain | 70,976 (56,713 + 14,263) | 2 |
| compare-rev12 | large, plain | 65,948 (57,642 + 8,306) | 2 |
| compare-rev32 | large, -O | 68,097 (58,936 + 9,161) | 2 |

The others now split too: compare-rev12 small plain (54,935 + 7,915) and large -O (53,137 + 7,658), compare-rev31
large plain (56,156 + 14,126) and -O (58,758 + 4,299), compare-rev32 small -O (55,175 + 8,578) and large plain
(55,182 + 20,140), compare-rev34 large plain (54,574 + 6,406). The bound's slack: median 1 byte, worst 7,968.

## Next (the owner, 2026-12-07)

After the code split, the next unit is the r0 pointer stage. It keeps a pointer in r0 across accesses, so the large
model stops rebuilding argument pointers into r0 for each access, and stops loading and storing the pointer as 4
bytes on every `*p++`. Its aim is to close the large model's gap to vbcc -O0, which after C4(e) is: create +8.0%,
lookup +10.5%, the whole run +8.8% (plans/c4e-large-speed.md). It will get its own plan, with questions.

## The owner's answers on the deviations (2026-12-07)

"as recommended, and bring oodos 1 and 2 forward"

- **PDCLib's stream drivers stay skipped in the large model with `-O`.** The plan's premise was wrong. Each driver's
  `main()` is one function larger than a bank (about 70 KB unoptimised and 83 KB with `-O`), and the split can't
  split a function. They must be refused with "more than the code bank limit", so a driver that starts fitting
  fails the run. Splitting PDCLib's test driver into several functions is left for later.
- **ld65's `fillgap` is kept.** It wasn't in the plan; the alternative was to drop CODE4 and LIBCODE2 from
  oo2-large.cfg.
- **Order after this unit:** first a short unit for oodos's D2-switch asks 1 and 2 (oodos hw/future/d2-switch.md):
  1. a freestanding large-model start, for an image with no crt0 and no OODOS calls;
  2. `<oodos.h>` usable alongside oodos's frozen `os.h`.
  Then the r0 pointer stage, then oodos's asks 3 to 5.

## The owner's answers on the review (2026-12-07)

"as recommended"

- **F1 (major), fixed: the OO-2 configs can't link a split.** On oo2.cfg and oo2-large.cfg CODE2 was bank 2, shared
  with LIBCODE and the data's images, and CODE3 was the S1 trial's hand-packed bank 3, so the split's program
  overflowed bank 2 (by 9,707 bytes; 10,031 with -O; 16,660 on oo2-large with -O). CODE2-CODE4 get a bank each, by
  fillgap as in the other configs. The S1 trial's hand placements get names of their own: BANK2CODE (after the
  library in bank 2) and BANK3CODE (bank 3). S1 must pass in both models, the large image within the harness's
  $30000 bytes, and an unsplit image must stay byte-identical. A link-only check of split.sh's program against both
  OO-2 configs, plain and -O, is added, and shown to fail against the old configs.
- **F2, documented: one limit for every segment.** A function between the limit and 65,536 bytes is refused even
  though CODE2-CODE4 have a bank each. cc65.sgml gives the way round: `--code-bank-limit 65536` with
  `#pragma code-name ("CODE2")` for that function. No code change.
- **F3, fixed: the bound check in the gate.** split.sh compares each function's `-v -v` count with its assembled
  size (each function's code in a segment of its own in the `.s`, sizes by od65 --dump-segsize) over its program and
  test/oocc/c; a function counted below its size fails the run, and so does a run that compares none. Shown to fail
  against a count cut on purpose.
- **F4, fixed:** natively, the over-limit error gets cc65's "N errors generated" summary.
- **F5, documented:** the configs give CODE to CODE4, so four times the limit is the most code one file can have,
  and a lower limit needs more segments (cc65.sgml, doc/oodos.md).
- **F6, documented:** a comment at CS_SizeBound: entries the optimiser makes (OptFarPointer) have known sizes, so
  they need no asm mark.
- **F7, fixed:** cl65's long options in alphabetical order, --code-bank-limit before --code-label, with its function.
- **The commit-message slip:** 0375782eb's message was given on stdin (`git commit -F -`), not from a file in the
  scratchpad as the process asks. Recorded here; nothing else to do.

### The review's fixes, built (2026-12-07)

- **F1.** oo2.cfg: CODE2–CODE4 in banks 4–6, LIBCODE2 in bank 7; oo2-large.cfg: banks 6–8 and 9, past DBANK (4) and
  HEAP (5). S1's hand placements are BANK2CODE and BANK3CODE, in their old banks. (This replaces the Progress
  section's OO-2 bullet above.) S1 passes in both models; its images are byte-identical to the old configs' (the
  large one 177,981 bytes, within $30000), as is a small program's. split.sh links its program by the OO-2's config
  of its model; against the old configs it fails in all four builds, CODE2 overflowing BANK2 by 9,707 (small),
  10,031 (small -O), 16,336 (large) and 16,660 (large -O) bytes.
- **F3.** split.sh checks the count against od65's size of each function (a segment each in the `.s`) over its
  program and test/oocc/c: 333 functions a build, in about a second. Against a count cut by 1% (in place, put back
  and rebuilt after) it failed: "main 1553 1566; main 120 121; main 1095 1106".
- **F4.** "1 errors and 0 warnings generated." now follows the over-limit error; run.sh checks it.

# C3: the optimiser for 65816 code — plan

BRIEF.md's stage C3: "the optimiser for 65816 code: peephole passes for 16-bit idioms; done when: measured gains,
no regressions". After C2 the owner kept vbcc for OODOS and will revisit D2 after C3 (plans/c2-oo2.md), so C3's
measure is the one D2 needs: oodos's S1 trial, oocc against vbcc `-O0` on kit oo2/0.8.

Tier `undeployed`, class `behaviour`; split into units (question 1), each its own branch, gate on both machines,
and review round. The 6502 output unchanged throughout.

## Where the cycles go (2026-12-05, main d5dfd27e3)

A sampling profiler (scratch: the trial run on kit 0.8, the program counter read every 1,000 cycles, mapped to
modules through ld65's map), over the whole trial, 1,213,441 samples:

| Module | Share | What |
|---|---|---|
| liboofs `bytes.c` | 57.3% | `oofs_crc32` and `oofs_crc32c`, a nibble table, a byte at a time |
| the trial's `s1.s` | 17.7% | `oo2_farcopy`, the RAM disk's copy: a word at a time by `[dp],y`, about 14 cycles a byte |
| liboofs `log.c`, `node.c`, `btree.c` | 15.9% | |
| the library's `memset`, `memmove`, `memcpy`, `memcmp` | 5.6% | PDCLib's C, a byte at a time |
| everything else | 3.5% | |

oocc's code for `oofs_crc32`'s loop shows what costs (cc65 `--native816`, no optimiser): each 32-bit value is
moved between A, X and Y around every operation (`tay` `txa` ... `tax` `tya`), stored to its stack slot and loaded
straight back, its high word masked with `and #$0000` where `ldx #0` would do, shifted through the direct page a
bit at a time, and pushed and pulled around each table read. That is the code generator's templates
(`src/cc65/codegen816.c`) composed one `g_*` call at a time, with nothing to see across them.

**Where an optimiser goes:** the native back end's code goes into cc65's code segment as parsed entries, with the
65816's opcodes and stack-relative addressing (C1(a), question 5a), and cc65's optimiser skips them
(`codeopt.c`: `if (!S->Optimize || Native816)`). Its steps assume the 6502's 8-bit registers, so they can't run on
16-bit code, but a 65816 pass can work on the same entries.

## The design

Three units, measured after each on the S1 trial (its cycles, liboofs's code) and the native suites:

- **C3(a), the library and the trial's copy:** `memcpy`, `memmove` and `memset` in assembly (`MVN`/`MVP` for the
  copies: 7 cycles a byte; 16-bit stores for the fill), `memcmp` a word at a time where it can; `oo2_farcopy` by
  `MVN` (its banks are operands, so through a small stub in bank 0 RAM written per call). Not the compiler, but 23%
  of the trial's time and cheap.
- **C3(b), the code generator's templates:** a 32-bit value kept in A and X across an operation instead of shuffled
  through Y; the high word of a widened byte set by `ldx #0`; constant shifts of a long by whole bytes and words as
  moves; a table read by `lda abs,x`/`(dp),y` without the push and pull; a value just stored not loaded again when
  the next template starts by loading it. Each where `codegen816.c` makes the waste.
- **C3(c), a peephole pass on native code** (`src/cc65/codeopt816.c`), run where cc65's optimiser runs: what crosses
  templates — a store and load of the same slot, transfer chains that cancel (`tay` ... `tya`), loads whose value
  is unused, branches to branches, `jmp` to the next line; each step with a test of its own.

Each optimisation must keep every native suite passing (`run`, `val`, `pdclib`, `ref`, `misc`, the OO-2's library
and the S1 trial) with the optimiser on and with it off (question 2).

## Tests

- The suites, natively, with and without the optimiser; the S1 trial with it. Each peephole step gets a test that
  feeds it the pattern and a near miss (a store and load of the same slot with a call between, which must stay).
- `test/val`'s three left out for size (`compare-rev12`, `compare-rev31`, `compare-rev32`) and PDCLib's four
  stream-printf drivers come back when their code fits a bank (C1(e)'s answer 9), each unit trying them.
- The figures recorded after each unit, beside vbcc's: liboofs's code, mkfs, a create, a lookup, the stack.

## Risks

- A peephole step that's wrong only in a rare context: the near-miss tests, the suites both ways, and the S1
  trial's byte-for-byte comparison (a wrong optimisation shows as a different RAM device or COM1 line).
- The 65816's register widths: every pass works on 16-bit code with `REP`/`SEP` regions (the back end's byte
  stores); a step must not move code across a width change.

## Questions for the owner (2026-12-05)

1. **The units and their order.**
   - (a) C3(a) the library and the trial's copy, then C3(b) the templates, then C3(c) the peephole pass.
   - (b) C3(b) and C3(c) only: the library's routines are C2's or a later stage's.
   - (c) Another order.

   **Recommended: (a).** C3(a) is the cheapest gain (about a fifth of the trial's cycles) and small; C3(b) fixes the
   waste where it's made, so C3(c) only has to see what crosses templates.
2. **When the optimiser runs.**
   - (a) As cc65's does: with `-O` (and `-Oi`, `-Or`, `-Os` where they mean something natively), off without; the
     native suites run both ways, and the S1 trial with `-O`.
   - (b) Always, natively.

   **Recommended: (a).** It keeps cc65's meaning of its options, and the unoptimised code stays a reference that a
   wrong optimisation can be checked against. Running the native suites twice costs seconds.
3. **What "done" is.**
   - (a) A target: liboofs's code and the trial's cycles (mkfs, a create, a lookup) at or below vbcc `-O0`'s on the
     same kit, the figure D2's revisit needs; each unit's figures brought to the owner, who can stop C3 short of it.
   - (b) BRIEF's words only: measured gains and no regressions, the owner deciding when it's enough.

   **Recommended: (a).** It gives D2 its question's answer. It is a target, not a gate: if the units fall short, the
   figures say by how much and the owner decides.
4. **C3(a)'s `oo2_farcopy` stub.** `MVN` takes its banks as operands, so a copy between bank 0 and the RAM disk's
   banks needs the operands written at run time.
   - (a) A four-byte stub in the trial's bank 0 data (`MVN`, then `RTL`), its operands written per call: the code is
     in RAM, as all the OO-2's programs are.
   - (b) Keep the word loop; leave `oo2_farcopy` as it is (17.7% of the trial stays).

   **Recommended: (a).** It's the trial's own glue, not liboofs; vbcc's build copies with its library's far
   `memcpy`, so leaving oocc's at twice the cost would measure the glue, not the compiler.

The answers are recorded verbatim below before code.

## The owner's answers (2026-12-05)

> as recommended

1. (a): three units in order: C3(a) the library's `memcpy`, `memmove`, `memset` (and `memcmp`) in assembly and the
   trial's `oo2_farcopy` by `MVN`; C3(b) the code generator's templates; C3(c) a peephole pass on native code.
2. (a): the optimiser runs with `-O` (and `-Oi`, `-Or`, `-Os` where they mean something natively), off without; the
   native suites run both ways, the S1 trial with `-O`.
3. (a): the target is liboofs's code and the trial's cycles (mkfs, a create, a lookup) at or below vbcc `-O0`'s on
   kit 0.8; each unit's figures go to the owner, who can stop C3 short of it.
4. (a): `oo2_farcopy` copies by `MVN` through a four-byte stub in the trial's bank 0 data, its operands written per
   call.

## Progress

### C3(a): the library's block routines and the trial's copy (2026-12-05)

On this branch with the plan (the later units each branch from main once it merges).

- `libsrc/native816/string/`: `memcpy` (MVN), `memmove` (MVN upward when the destination is below the source, MVP
  from the ends otherwise), `memset` (the first byte, then MVN from each byte to the next), `memcmp` (a byte at a
  time with 8-bit A; the result PDCLib's, the difference as unsigned chars), 7 cycles a byte for the moves. PDCLib's
  C for the four is out (the Makefile's `PDCLIB_OUT`), built by a static pattern rule so make can't find the C by
  vpath first (it did, until the rule).
- Tests: `test/oocc/c/memops.c` against byte loops (lengths 0-3 and 257 at even and odd places, overlaps a byte and
  12 apart each way, the guard bytes, the values returned, memset's low byte, memcmp's unsigned result first and
  last); seen to fail against a memmove that always moves up (6), a memset a byte short (4) and a memcmp that
  returns 1 for any difference (16). PDCLib's drivers for the four run with `-DREGTEST`, which leaves out their own
  C copy, so they test the library's.
- `oo2_farcopy` (the trial's `s1.s`): MVN through a four-byte stub in bank 0 data, its banks written per call
  (answer 4); the trial's RAM device comparison guards it.

The S1 trial, kit 0.8 (the code sizes don't move: liboofs's code is the compiler's):

| | vbcc `-O0` | oocc at C2 | oocc after C3(a) |
|---|---|---|---|
| mkfs (cycles) | 2,987,480 | 7,466,658 | 3,296,375 |
| a 4 KB create (median) | 5,431,967 | 9,574,665 | 8,224,029 |
| a lookup (median) | 184,967 | 275,129 | 204,630 |
| the whole run | 680 M | 1,214 M | 1,045 M |
| the stack (bytes) | 581 | 427 | 430 |

### C3(a) review round 1 (2026-12-05, at 6c0158cb0): the owner's disposition

> I had the agents working on the OO-2 fix the bug, F1 should be fixed in BIOS 0.9

> as recommended

- F1 (major, the ROM's): the OO-2 BIOS's IRQ handlers (`IRQ_IN`/`IRQ_OUT`, oo-2 `backplane/bios/core.s`, BIOS
  0.8 and before) go 8-bit without saving Y, so an interrupted program gets Y back with its high byte 0; MVN and
  MVP keep their destination in Y, so a key or a serial byte during a block move sends the rest elsewhere. Fixed
  in oo-2's BIOS 0.9 (the owner's agents); oocc moves its pin to the kit that carries it (ooe-6502's oo2/0.9, with
  vbcc's figures re-measured on it), as a change of its own. The harnesses raise no interrupts, so no figure here
  depends on it. Not by SEI in the routines: the I flag is the caller's.
- F2 fixed: `pdclib.sh` fails a driver that prints `FAILED:` as well as one that exits non-zero (memcmp's and
  stdarg's drivers return 0 whatever they find). Seen: memcmp's driver against a memcmp that always returns 0 fails.
- F3 accepted: a memmove choosing its direction by a signed compare passes memops.c, whose addresses are all below
  $8000; catching it needs an object across $8000.

### Kit oo2/0.9 (2026-12-05): C3(a)'s F1 taken up

ooe-6502 449fbbe (its main: kit oo2/0.9, BIOS 0.9, whose COM1 and USB interrupt handlers keep A, X and Y at 16 bits
and D; the test API 0.12.0) is oocc's pin, and the OO-2's tests (`test/oo2/lib.sh`, `test/oo2/s1.sh`) run on kit
0.9. On it the S1 trial's figures, oocc's (at main 231b9b081) and vbcc `-O0`'s (its C2 image), are kit 0.8's to the
cycle: mkfs 3,296,375 and 2,987,480, a create's median 8,224,029 and 5,431,967, a lookup's 204,630 and 184,967, the
stack 430 and 581 bytes; both runs the host's byte for byte. The harnesses raise no interrupts, so the BIOS's change
moves nothing here; it matters to a program run under the monitor with its interrupts on.

### C3(b): the code generator's templates (2026-12-05)

Profiled again on kit 0.9 after C3(a), by function: `oofs_crc32c` (the intent log's CRC-32C, a byte at a time
from a 1 KiB table) 54.7% of the trial, the RAM disk's MVN stub 10.2%, `oofs_crc32` 7.5%, `oofs_tx_end` 7.1%.
The templates changed, each measured on the trial and kept only if it held every suite:

1. A constant shift of a long by 8 or more moves bytes through r1 (bytes 0-3 only; r2 is the helpers'), then
   shifts what is left a bit at a time (it shifted every bit through the direct page: 112 cycles for `>> 8`).
2. A constant AND, OR or XOR of a long works word by word only where the constant needs it (`ldx #0` for an AND
   whose high word is 0; nothing for a word ANDed with $FFFF or ORed or XORed with 0).
3. A load through a pointer is `tay; lda a:Offs,y` (`ldx` and `lda` for a long): the address is in A and the data
   in bank 0 with DBR 0 (it was `sta r0; ldy #Offs; lda (r0),y`).
4. An add, AND, OR or XOR whose left operand is on the stack uses it there (`adc 1,s`, and `3,s` for a long's
   high word) and drops it with PLY, which keeps A and X.
5. A call by name to a function of one parameter in A makes no frame: the argument stays in A where it is
   loaded, kept across deferred increments (`f(i++)`) by `DoDeferred`'s `SQP_KEEP_EAX` (it was stored to a frame
   and pulled back). A call through a pointer keeps its frame, since the pointer is loaded after the argument.

Tests: `test/oocc/c/longconst.c` (generated: every constant shift count 1-31 each way, signed and unsigned, and
AND, OR and XOR with constants whose words are 0, $FFFF or neither, on six values, against the host's results;
seen to fail without the sign fill, check 117, and with an OR of $FFFF clearing its word, check 563) and
`test/oocc/c/onearg.c` (the deferred cases; seen to fail, 1, without the keep). Both pass with main's compiler too.
`test/val`'s `compare-rev12` now fits a bank (62,850 bytes of code) and passes: back in `val.sh`'s run. The other
six left out for size (`compare-rev31` and `-32`, 65,936 and 70,976 bytes; PDCLib's four stream printf drivers,
68,000 to 69,587) are still over.

The generator for longconst.c (Python 3, run from the repository's root):

    vals = [0x12345678, 0x87654321, 0xFFFFFFFF, 0x80000000, 0x00000001, 0x00FF8001]
    consts = [0, 0xFFFFFFFF, 0x0000FFFF, 0xFFFF0000, 0xFF, 0x00FF0000, 0x12340000, 0x5678, 0xFFFF1234,
              0x1234FFFF, 0x0F0F0F0F]
    # for each value: for c in 1..31, (u << c), (u >> c), and (signed) s >> c; then for each constant, u & k,
    # u | k, u ^ k; each "if (expr != 0x%08XUL) no(code);" with codes counting from 1, masked to 32 bits

The S1 trial, kit 0.9:

| | vbcc `-O0` | after C3(a) | after C3(b) |
|---|---|---|---|
| liboofs's code (bytes) | 123,749 | 154,360 | 144,491 |
| mkfs (cycles) | 2,987,480 | 3,296,375 | 3,087,451 |
| a 4 KB create (median) | 5,431,967 | 8,224,029 | 6,281,237 |
| a lookup (median) | 184,967 | 204,630 | 181,725 |
| the whole run | 680 M | 1,045 M | 797 M |
| the stack (bytes) | 581 | 430 | 430 |

What is left for C3(c), seen in liboofs's code: a comparison made into 0 or 1 only to be branched on (`cmp`,
`beq`, `lda #0`, `bra`, `lda #1`, then `jeq`), about 1,300 branches to the next line, a value stored to its slot
and loaded straight back, and a table's address added and then indexed (`adc #table; tay; lda a:0,y`).

### C3(b) review round 1 (2026-12-05, at 12e92bbad): the owner's disposition

> as recommended

The reviewer found no correctness bug in the five changes: 599 seeded random programs gave the same output from
this compiler and main's, and each change's edge cases were probed directly.

- F1 fixed: `onearg.c` checks that X is kept as well as A across a deferred operation for a 4-byte argument (a long
  whose increment carries into its high word; a function pointer picked by `fpa[l++]`). Seen: against a compiler
  whose DoDeferred keeps only A, it fails (11); it passed before.
- F2 fixed: `OnStack`'s `Extend`, which could never act (a forced char is pushed as one byte and turned away first),
  dropped, and the comment says why.
- F3 for C3(c): a shift by 9-15 or 25-31 reloads A and X from r1 and stores them straight back before the bit loop:
  the store and load across steps that C3(c)'s pass removes.
- F4 accepted: a long's `(Offs + 2) & 0xFFFF` would wrap for a member at offset $FFFE or more, which no bank 0 object
  has.

### C3(c): the native optimizer, `-O` (2026-12-05)

- `src/cc65/codeopt816.c` runs in place of cc65's optimizer natively (`codeopt.c`'s RunOpt), with `-O` only
  (answer 2): cc65's jump steps (dead jumps, dead code, jump cascades, branch distance), which don't depend on
  register widths, and seven of its own. Each changes a register or flag only where a liveness scan shows it dead
  on every path (it follows branches and jumps, up to four on each path; a SEP, a loop or anything unknown ends it
  unproven):
  - BoolBranch: a comparison made into 0 or 1 only to be branched on, made into the branches;
  - BranchOverJump: `bxx L; jmp X; L:` made one inverted long branch;
  - StoreLoad: a store to a stack slot or pseudo-register and its load straight back (a long's too);
  - LoadStore: a load and a store straight back to the same place (C3(b)'s F3, a long's shift by 9-15 or 25-31);
  - TableIndex: `clc; adc #table; tay; lda a:n,y` made `tay; lda a:table+n,y`, only for an offset known not
    negative (an AND, then left shifts): an index doesn't wrap at $FFFF as ADC does (test/val's bug3010 found it);
  - CmpZero: `cmp #0` after the insn that set N/Z from A, read only by a Z or N branch, C dead on both paths;
  - UnusedWrites: a transfer, or a load of a constant, a slot or a pseudo-register, whose results are all dead.
- Branches are all made long, then shortened while the code shrinks: the templates' BRAs may be moved out of reach.
  A native immediate counts 3 bytes in `opcodes.c` (REP's and SEP's 2), so distances are right.
- `OOCC_OPT816_OFF` names steps to leave out, to find which one a wrong result comes from.
- `-O`: the library and the S1 trial are built with it; `ci/check.sh` runs the native suites and the OO-2's library
  tests again with `OOCC_OPT=-O`; `main.c`'s note that `-O` is ignored natively is gone.
- `test/oocc/c/peephole.c`: each step's pattern and a near miss. Each step broken in turn fails it, except two
  checks the templates give no way to reach: CmpZero's C (its only `cmp #0` with C read after reaches it with C
  already 1) and LoadStore's X slot (no template stores A back and X elsewhere).
- With `-O`, `compare-rev31`, `compare-rev32` and PDCLib's four stream printf drivers fit a bank, and run (C1(e)'s
  answer 9).

The S1 trial, kit 0.9, with `-O` (with the review's fixes: F1's tighter bound costs 835 bytes and 0.1%):

| | vbcc `-O0` | after C3(b) | after C3(c) |
|---|---|---|---|
| liboofs's code (bytes) | 123,749 | 144,491 | 119,466 |
| mkfs (cycles) | 2,987,480 | 3,087,451 | 2,943,665 |
| a 4 KB create (median) | 5,431,967 | 6,281,237 | 5,794,960 |
| a lookup (median) | 184,967 | 181,725 | 173,638 |
| the whole run | 680 M | 797 M | 735 M |
| the stack (bytes) | 581 | 430 | 430 |

All under vbcc `-O0`'s but a create, 6.7% over. A profile of the run (a sample every 1,000 cycles): `bytes.c`'s
two CRCs 58%, the trial's MVN stub 14%, `log.c` 10%, `node.c` 8%. What is left in the CRC loop is the templates':
a long's `eor` with the stack (`phx; pha` ... `eor 1,s; tay; txa; eor 3,s; tya; ply; ply`) and `n--` on a long
(the value saved by PHP around the subtraction).

### C3(c) review round 1 (2026-12-05, at a63998b03): the owner's disposition

> as recommended

The reviewer ran about 3,000 seeded random programs with every step on against every step off; all agreed but
for F1.

- F1 fixed (major): TableIndex's bound let a mask with bit 15 through (a byte table's `i & ~1`, `and #$FFFE` with
  no shift), so a negative offset from a symbol plus a constant read bank 1: 12 of 600 random programs. The mask,
  shifted, must now stay below $8000. `peephole.c` checks it (51: a byte table and an int table, an index of -2
  through `& ~1`); against the old bound it fails.
- F2 fixed: a call is taken to read Y as well as A and X (inline assembly may pass something in Y; the compiler's
  calls don't). Seen: the reviewer's inline-assembly `ldy` before a `jsl` stays with `-O`.
- F3 fixed: TableIndex needs C dead after the loads, and A unless one of them is an LDA (it changes both). No
  template reaches it today: correct by reading.
- F4 fixed: an indexed pseudo-register (`r0,x`) is no longer a "same slot" (X may change between). Only inline
  assembly could reach it: correct by reading.
- F5 documented: only the word `-O` brings back the six oversized tests; the library is built with `-O` always, so
  the gate's unoptimised run links an optimised library.

Logged, not this unit's (found by the reviewer, there before C3(c)): **unoptimised, a large expression can fail
to assemble**, "Range error" on a template's BRA, in 38 of 590 random programs; `-O` settles branch sizes, so it
hides it. To fix next, before C4, as a unit of its own.

### C3(e): the CRC loop's templates (2026-12-06)

After C3(c), only one S1 figure was over vbcc `-O0`'s: a create, 6.7% over. It is mostly liboofs's `oofs_crc32c` and
`oofs_crc32` over 4 KB blocks (`bytes.c`, 58% of a sampled run). These changes were made in `src/cc65/codegen816.c`,
where the waste is generated. Each was measured on the trial and is kept because it makes the create faster.

1. **A long XOR, OR or AND with its left operand on the stack and a right operand whose high word is known to be 0**
   (`crc ^ *p`: the byte is made long by `ldx #$0000`). OnStack emits `eor 1,s; plx; plx` (OR: `ora`): the
   result's high word is the operand's own, pulled straight into X. AND emits `and 1,s; ply; ply`, keeping X at 0.
   That is 15 cycles instead of 26-28 (`eor 1,s; tay; txa; eor 3,s; tax; tya; ply; ply`). No form beat the general
   case's 28 cycles (storing the low word over the operand and pulling it back costs 29), so that case is unchanged.
   An add (`clc` first) isn't changed.
2. **A long's `n--` or `n++` whose result isn't wanted** (DoDec and DoInc with `CF_NOKEEP`: a statement's, or a
   deferred one at a sequence point after the old value has been tested, as in `while (n--)`). LongStep works on
   the variable in place, a local's `n,s` or a static's `a:name`:
   - `--`: `lda lo; bne L; lda hi; dec a; sta hi; lda #$0000; L: dec a; sta lo`.
   - `++`: `lda lo; inc a; sta lo; bne L; lda hi; inc a; sta hi; L:`.
   In the loop this is 15 cycles instead of 41 (the long loaded into A/X, the subtraction's TAY/TXA shuffle, and
   both words stored). A and X are left undefined: under `CF_NOKEEP` the old template overwrote both too.
   Compound assignments (`n -= 5`) never reach LongStep, since they aren't `CF_NOKEEP`. A general form for other
   constants was written first and then taken out, because nothing reached it.

**Why HighWordZero is sound.** It holds only when the last entry in the function's code segment is `ldx #$0000`
and no label is pending (`CS_HavePendingLabel`).
- In cc65's code segment, an entry can be reached other than by falling through only by a jump or branch to a
  label attached to it. A label defined for the next instruction (`g_defcodelabel`) waits in the segment's
  pending list until that instruction is added. So with none pending, the template's first instruction is
  reached only from the `ldx`, and X is 0 there.
- The `?:` in `l ^ (t ? l2 : *p)` is the case the label check is for: the byte's branch ends with `ldx #$0000`, but
  the long's branch joins at the pending label. `crcloop.c` checks it.
- The front end never puts or moves code between that `ldx` and the template's instructions. In `hie_internal`
  (expr.c) the right operand is loaded (`LoadExpr`, ending with n816_reglong's `ldx #$0000` for an unsigned
  value), then `g_typeadjust`, then the generator (`Gen->Func`). No code mark is taken between them, so neither
  `RemoveCode` nor `MoveCode` can cut or insert there. The only `RemoveCode` on that path (`Mark2`, a constant
  right operand) makes the operation `CF_CONST`, which OnStack turns away first. Moves made by outer constructs
  (a `for` loop's increment, arguments) move whole expressions, the `ldx` and the template together.
- A `g_typeadjust` that emits code (n816_toslong) ends with `ldx r1+2`, so it never looks like a zero.
- With `-O`, UnusedWrites may later delete the `ldx #$0000` where X is dead after it. In the XOR and OR form X is
  then dead, since `plx` overwrites it. In the AND form X is the result's high word and stays live, so the `ldx`
  stays.

**Measured and dropped:** an int's or char's `+= 1` and `-= 1` as `inc a` / `dec a` (`p++`) made liboofs 289
bytes smaller, mkfs and a lookup slightly faster, but a create 13,399 cycles slower. In the CRC loop the CLC it
saved was what made C dead before the `while (n--)` test's PHP. Without it, C3(c)'s TableIndex scan sees C live
at the PHP and keeps `clc; adc #_crcc_table` on every byte.

**test/oo2/s1.sh fixed:** its `seg()` used awk's `v ? v : 0`. mawk reads a hex size like `000E83` as the number 0
(0e83), so these templates' LIBCODE of $0E83 bytes counted as 0 and the packing overflowed bank 2. Main passes
only because its LIBCODE size, `000E8C`, isn't of that form. The test is now `v != ""`.

**Tests:** `test/oocc/c/crcloop.c` covers:
- XOR, OR and AND with a byte through a pointer, an unsigned int, a signed int and a signed char made long, a long,
  and operands the other way round, on four left values, with both words of every result checked;
- a long local's and static's `++` and `--` (statement, and tested as they step) and `+=`/`-=` of constants, from
  0, 1, $FFFF, $10000, $10001, $FFFFFFFF and $12345678;
- the `?:` case;
- `while (n--)` over $10001 counts;
- CRC-32 and CRC-32C of "123456789" in liboofs's shape.

It passes with main's compiler. Each deliberately broken template fails it, without and with `-O`:

| Break | Fails at check |
|---|---|
| XOR/OR's `plx; plx` made `ply; ply` | 43 |
| AND's `ply; ply` made `plx; plx` | 45 |
| HighWordZero without its label check | 214, the `?:` |
| `--` without the `lda #$0000` after the borrow | 103 |
| `++` with its `bne` made `bra` (never a carry) | 137 |

logic0-logic3 are generated (Python 3). For each left value in `0x12345678, 0x00005678, 0xFFFF0000, 0x80000001`
and each expression in `l ^ *p, l | *p, l & *p, l ^ u, l | u, l & u, l ^ s, l & s, l ^ sc, l | sc, l ^ l2, l & l2,
l | l2, *p ^ l, u & l`, with `*p = 0xA5, u = 0xBEEF, s = -2, sc = -3, l2 = 0x0F0F1234`, it emits
`if ((expr) != 0x%08XUL) return code;`, the result masked to 32 bits (s and sc sign-extended), codes counting from
43.

**The 6502's output** is unchanged: `test/val` was compiled for `-t sim6502` with no option, `-O` and `-Osir`, by
main's compiler (fb6ee22e9) and this one. All 318 files that compile are identical but for the version comment.

The S1 trial, kit 0.9, with `-O`:

| | vbcc `-O0` | after C3(c) | after C3(e) |
|---|---|---|---|
| liboofs's code (bytes) | 123,749 | 119,466 | 119,171 |
| mkfs (cycles) | 2,987,480 | 2,943,665 | 2,843,125 |
| a 4 KB create (median) | 5,431,967 | 5,794,960 | 5,321,742 |
| a lookup (median) | 184,967 | 173,638 | 172,908 |
| the whole run | 680 M | 735 M | 674 M |
| the stack (bytes) | 581 | 430 | 430 |

A create is now 2.0% under vbcc `-O0`'s, so every S1 figure is under it. Each change's share, measured with the
other in place:
- HighWordZero: a create 5,488,470 without it, 166,728 cycles;
- LongStep: 5,628,232 without it, 306,490 cycles.

### C3(e) review round 1 (2026-12-06, at 92051a1bf): F1 and F2, tests only

- F1 fixed: nothing failed without LongStep's `CF_NOKEEP` check. `crcloop.c` now uses each step's value
  (`x = ++n`, `x = --gn`, `x = (n += 1)`, `x = (gn -= 1)`) from the seven start values. With the mask made
  `(Flags & (CF_CONST | CF_TEST)) != CF_CONST`, it fails (2), plain and with `-O`.
- F2 fixed: nothing failed without OnStack's `First == 0`, which keeps an add away from the high-word-0 form. It
  checks `l + *p` and `*p + l` with and without a carry into the high word ($1FFFF + $FF = $200FE). With
  `First == 0` dropped, it fails (216), plain and with `-O`.

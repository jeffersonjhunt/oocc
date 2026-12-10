# Step 3 of the r0 stage: values kept in the direct page across a loop — plan

The owner, 2026-12-07: "go step 3". This is the step plans/r0-pointer.md left for a unit of its own ("a loop's
pointer kept in `r0`"), after steps 1, 2 and 4 merged (cf2407be9). Tier `undeployed`, class `behaviour`. One branch
(`perf/r0-loop`), both gates (x86-64 on the build host), and one adversarial review.

## Why

After cf2407be9, oocc's large model on the S1 trial, against vbcc `-O0`: create +0.8%, lookup +4.2%, whole run
+1.6%. The profile puts 38.7% of the large run in liboofs's `oofs_crc32c`:

```c
while (n--)
    crc = (crc >> 8) ^ crcc_table[(crc ^ *p++) & 0xFF];
```

On main at `-O`, each pass of the loop:

- **copies `p` from the stack into `r0`** (`lda 16,s; sta r0+2; lda 14,s; sta r0`), reads `[r0]`, then steps `p` on
  the stack (`lda 8,s; clc; adc #1; sta 8,s`);
- **copies `crc` from the stack into `r1`** to take `crc >> 8` from its bytes, pushes it, and stores the result back
  on the stack;
- **counts `n` down as a long on the stack,** ten instructions.

RegTrack (step 1) can't help here. It forgets at every label, so nothing it knows survives the loop's back edge.

**The room for it is already in the convention.** Spec 5 gives each context 64 bytes of direct page. `r4`–`r7`
(`$10`–`$1F`, four 32-bit registers) are reserved as callee-saved "for C3's register allocation". No code uses them
today: neither compiled code nor the library's assembly, checked on main.

## The work

1. **Slot promotion, a native `-O` pass** (question 1).
   - A local or parameter's stack slot that is never addressed is moved into one of `r4`–`r7` for the whole
     function.
   - Each `lda k,s`/`sta k,s` of it becomes `lda r4`/`sta r4`, adjusted for the stack's moves, using RegTrack's slot
     model.
   - A pointer kept there is dereferenced directly: `lda [r4]` / `lda [r4],y`, or `(r4),y` in the small model, with
     no copy into `r0`. `p++` becomes `inc r4`, adjusted to the low word as 9.5 allows (C4(e)'s rule).
   - The function saves each register it uses on entry and puts it back before every return (callee-saved, spec 5).
2. **What qualifies** (question 2).
   - A 2- or 4-byte scalar: an int, a long or a pointer.
   - It is used inside a loop.
   - The function has no address taken of any local (no `tsc`-made address), no varargs, and no instruction the
     pass doesn't model.
   - Values are ranked by uses weighted by loop depth. A value is promoted only where the estimated saving beats the
     save and restore.
   - When unsure, the pass refuses.
3. **Then, measured one at a time** (as in C4(e) and the r0 stage, each kept only if it gains):
   - `n--` on a promoted long, as `dec`/`bne` on its words;
   - `crc >> 8` on a promoted long, read from its bytes in the direct page without the copy through `r1`.

The 6502's output is unchanged. `OOCC_OPT816_OFF` turns each step off, and with all of them off the output is
main's. The small model gains too, on purpose, as before.

## Tests

- **Correctness:**
  - the suites in both models, plain and `-O`;
  - the differential suite in both models, `-O`;
  - one long differential on fresh seeds before the review, at least 5000 per model.
- **New checks in test/oocc/c, both models.** Each is seen to fail against a broken pass:
  - a promoted register not saved, so a caller's value is lost: a recursive function and a callee that promotes,
    called from a caller that promotes;
  - not restored on an early return;
  - a promoted pointer stepped past an object's end, under the large harness (9.5);
  - a function whose local's address is taken, which must not be promoted;
  - a loop with a call inside it;
  - an interrupt handler: spec 8's stub gives the handler its own direct page, so `r4`–`r7` are the handler's own.
    Tested with run816's `--irq`, as the freestanding library's interrupt test does.
- **Unchanged elsewhere:** the 6502's output; `-O` output with the new steps off.

## Figures

The S1 trial in both models, before and after each step, beside vbcc `-O0`, with the large image's margin. Kept in
Progress, as before.

## Not this unit

- A general register allocator: more than one value per register, live ranges, or spilling.
- The unused-variable warning, which comes next.
- oodos's asks 3–5.
- (Review F3, a follow-up) The dead `pha; pla` left in a signed loop's compare (`lda r5+2; pha; pla; sec; sbc
  r4`): about 9 cycles a pass.
- (Review F4, a follow-up) DeadScratch counts a call to a runtime helper (`n816_*`) as reading all of `r0`-`r3`;
  the helpers' operand is in `r0` alone, so stores to `r1`-`r3` before one could go too.

## Questions for the owner

1. **The mechanism.**
   - (a) **Automatic promotion in the optimiser at `-O`.** liboofs and oodos's C gain unchanged. It builds on
     RegTrack's slot model, which a review has already tested.
   - (b) **cc65's own `register` storage class, natively** (`register` declarations, or `--register-vars` to make
     locals register by default). This is the front end's existing machinery, but liboofs doesn't write `register`.
     `--register-vars` picks by declaration order, not by use, and cc65's front end decides at the declaration,
     before it knows whether a loop uses the value.

   **Recommended: (a).** `register` could be honoured later as a hint.
2. **What qualifies.**
   - **Recommended:** 2- and 4-byte scalars used in a loop, in functions with no addressed local and no varargs,
     ranked by loop-weighted uses, at most four (`r4`–`r7`), one value per register, and only where the saving
     beats the save and restore.
   - Anything the pass doesn't model refuses the whole function.
3. **Telling oodos first.** This is the first use of `r4`–`r7`. Spec 5 has always said they're callee-saved ("any
   code that changes one puts it back"). But oodos's assembly that C calls, or that calls C, may never have had to
   care. It needs to keep `$10`–`$1F` of its direct page, or not use them.
   - **Recommended: yes,** a note through you before the merge, as with the warning. Their `head.s` and `oscall.s`
     are the places to check.
4. **The target.** **Recommended:** the large create and lookup at or below vbcc `-O0`'s, as before. It's a target,
   not a gate: the unit ends with the figures either way.

Say "as recommended", or answer by number. The answers are recorded below, verbatim, before any code.

## The owner's answers (2026-12-07)

The owner first asked whether these are bank 0 registers or the chip's own; told that `r0`-`r7` are the context's
direct page (ordinary RAM in bank 0, at D), not CPU registers, the 64 bytes spec 5 already gives each context, and that
the gain is dereferencing a 24-bit pointer where it sits, without the copy into `r0`. Then:

"as recommended"

1. (a): automatic promotion in the optimiser at `-O`; `register` possibly honoured later as a hint.
2. 2- and 4-byte scalars used in a loop, in functions with no addressed local and no varargs, ranked by loop-weighted
   uses, at most four (`r4`-`r7`), one value per register, only where the saving beats the save and restore; anything
   unmodelled refuses the function.
3. Yes: a note to oodos through the owner before the merge (`$10`-`$1F` of its direct page kept by its assembly).
4. Target: the large create and lookup at or below vbcc `-O0`'s; a target, not a gate.


## The owner's answers on the builder's report (2026-12-07)

"as recommended"

- The `jmp_buf` change is kept (`r4`-`r7` kept in it, 8 bytes to 24): correctness needs it.
- The return's labels moved onto the restore, which no negative test catches (no compiled RTL carries a label), is
  kept as a guard.
- Seed 741379's failure is upstream cc65's: main and the 6502 target do the same (reproduced by the coordinator). It
  is recorded in UPSTREAM-BUGS.md, not fixed here.
- The note for oodos (below) goes to the owner at merge time.

## The owner's answers on the review (2026-12-07)

"as recommended"

- **F1 (major): fixed.** diff.sh never reached PromoteSlots or the steps after it: every generated function's local
  `int arr[6]` has its address made by TSC, and the char types' 8-bit A refuses the model, so no function promoted
  (0 of 752 in 300 programs, both models). The 5000-seed runs this plan cited tested nothing of this unit. Now:
  `gen.py SEED promote` writes programs PromoteSlots acts on, diff.sh runs half its seeds again in that mode in every
  gate, both models, and fails if fewer than half of them promote; a long run on fresh seeds; promote.c check 9 for
  DecLong's borrow. (Tests, below.)
- **F2: fixed.** test/oocc/irq has a third stub, on the interrupted code's direct page, keeping `r0`-`r3` only: it
  must pass, so `r4`-`r7` survive an interrupt by the callee-saved rule alone. The headers say what each stub guards.
- **F3: a follow-up** (Not this unit).
- **F4: a follow-up** (Not this unit).
- **F5: fixed.** `<setjmp.h>`'s comment and spec 5's row say the `jmp_buf` is 24 bytes, from 8, and that code built
  against the old one must be rebuilt.

## Progress

Each step was measured with the S1 trial (`test/oo2/s1.sh`) in both models, the libraries rebuilt each time with the
same `OOCC_OPT816_OFF`. "base" is the branch with `PromoteSlots` off: its figures are main cf2407be9's to the cycle
(the steps after it run only where it moved something). "create" is a 4 KB create's median, "lookup" a lookup's, in
cycles; "run" the whole trial's cycles; "image" the S1 image's bytes; "stack" its deepest stack.

1. **Step 1: PromoteSlots. Kept.** commit 0220d17a9 (with the steps below, each its own `OOCC_OPT816_OFF` name),
   setjmp 847bc063d, tests dda566531
   - A native `-O` pass, after the others reach their fixpoint (`src/cc65/codeopt816.c`, "Values kept in r4-r7").
     A stack word's key is its offset less the bytes pushed since the entry, the depth known on every path by a
     worklist over the code, through pushes, pulls and moves of S. Overlapping operands merge into components; one of
     exactly two bytes is a word, and two words used near each other pair into a long or a pointer (the pair used
     together most first).
   - Each `k,s` operand on a word moved becomes its place in `r4`-`r7`; a push into it (PHA, PHX, PHY, as a local is
     made) is followed by a store there, a PEA by STZ or by LDY and STY (Y dead), a pull from it by a load. The words
     used are saved at the entry (`ldy r4; phy`) and put back before the RTL (`ply; sty r4`, the last saved first,
     the return's labels moved onto the restore). A stacked argument moved is copied in at the entry; the arguments
     left on the stack are further from S by the saved bytes, and nothing else moves.
   - Refused, the whole function: a call to setjmp; TSC other than in a move of S (a local's address); TCD, TDC,
     PHD, PLD, PHB, PLB, PHK, XCE, RTI, RTS, JSR; an instruction that stops the optimiser but SEP and REP; a jump with
     no target; an operand on the direct page but `r0`-`r3`; a depth not the same on every path, or not 0 at an
     RTL; a stack operand that isn't a number. Refused, the word: one in a call's arguments (the bytes popped
     straight after its JSL) or the return address, one PHP or PLP touches, one a push or pull covers in part.
   - Ranked by uses weighted by loop depth (1, 16, 256 for depths 1, 2, 3 and on), a load straight into `r0`-`r3`
     counted as more; a word costs 17 (its save and restore), 26 if it is an argument copied in; at most four values,
     each only where its gain is above its cost. A function with varargs makes its arguments' frame by stores, so the
     argument window refuses those words; the callee reads its own through a TSC-made address and is refused.
   - With it: **InPlace** (RegTrack: `[r0]`, `[r0],y` or `(r0),y` through `r4`-`r7` where they hold the same
     pointer), **DeadScratch** (a store to `r0`-`r3` nothing reads goes: the copy into `r0`; a call to a C function
     reads none of them, a runtime helper's and `__callr0` all), and **IncDP** (`lda r4; clc; adc #1; sta r4` as
     `inc r4`, on the low word only: 9.5).
   - `r4`-`r7` are named in the preamble only with `-O` and PromoteSlots on, so other output is as it was.
   - setjmp: the `jmp_buf` grows from 4 words to 12. setjmp keeps `r4`-`r7` there and longjmp puts them back into
     the direct page D was at setjmp's time: a longjmp passes over functions that never put back their callers'
     values. A function that calls setjmp is refused (its locals as last stored, after the jump).
   - Gain, large: create 5,473,326 to 5,030,931 (−8.1%), run 690.8 M to 633.4 M, mkfs 2,870,002 to 2,790,900; image
     +915 bytes, stack +52 (the saves). Small: create 4,919,883 to 4,692,609 (−4.6%). Of this, IncDP alone: large
     create 5,109,543 to 5,030,931, small 4,771,347 to 4,692,609.
2. **DecLong: `n--` on a long in `r4`-`r7`. Kept.** In commit 0220d17a9.
   - `while (n--)` on a promoted long, as `lda r6; bne; lda r6+2; beq; dec r6+2` then `dec r6`: the borrow by the
     low word's test, and the value after the loop (−1) by the exit's own DECs.
   - Gain on step 1: large create 5,030,931 to 4,895,839 (−2.7%); small 4,692,609 to 4,557,517.
3. **DPBytes: `crc >> 8` from the long's bytes. Kept.** In commit 0220d17a9.
   - RegTrack's: a read of `r0`-`r3`'s bytes (as `crc >> 8` takes `r1+1`) is a read of `r4`-`r7`'s where they hold
     the same, so the copy into `r1` goes (DeadScratch), with `and #$00FF` on a byte's load.
   - Gain on step 1: large create to 4,818,581 (−4.2%); small to 4,488,215.
4. **SlotForward (from the profile). Kept.** In commit 0220d17a9.
   - RegTrack's: a stack word's read where `r4`-`r7` hold the same value (a word saved there, or an argument copied
     in) reads the direct page instead.
   - Gain on step 1: large create to 4,860,553 (−3.4%); small to 4,522,149.

All of them together: large create 4,362,667 (−20.3% on main), small 4,028,711 (−18.1%).

### The figures

| | mkfs | create | lookup | run | liboofs code | image | stack |
|---|---|---|---|---|---|---|---|
| vbcc `-O0` | 2,987,480 | 5,431,967 | 184,967 | 680 M | 123,749 | | 581 |
| base, large (main) | 2,870,002 | 5,473,326 | 192,696 | 690.8 M | 149,247 | 168,595 | 531 |
| step 1, large | 2,790,900 | 5,030,931 | 192,063 | 633.4 M | 149,870 | 169,510 | 583 |
| step 1 + DecLong, large | 2,764,409 | 4,895,839 | 191,863 | 616.1 M | 149,858 | 169,494 | 583 |
| step 1 + DPBytes, large | 2,789,804 | 4,818,581 | 191,207 | 606.8 M | 149,453 | 169,155 | 583 |
| step 1 + SlotForward, large | 2,761,442 | 4,860,553 | 191,176 | 611.5 M | 149,688 | 169,179 | 583 |
| **all, large** | 2,733,855 | **4,362,667** | **190,120** | **548.3 M** | 149,256 | 169,123 | 583 |
| base, small (main) | 2,766,129 | 4,919,883 | 163,701 | 625.6 M | 114,991 | 139,666 | 430 |
| step 1, small | 2,721,501 | 4,692,609 | 163,557 | 595.4 M | 116,868 | 141,937 | 474 |
| step 1 + DecLong, small | 2,695,010 | 4,557,517 | 163,357 | 578.0 M | 116,856 | 141,933 | 474 |
| step 1 + DPBytes, small | 2,720,405 | 4,488,215 | 162,685 | 568.8 M | 116,438 | 141,517 | 474 |
| step 1 + SlotForward, small | 2,692,061 | 4,522,149 | 162,620 | 573.4 M | 116,693 | 141,927 | 474 |
| **all, small** | 2,664,474 | 4,028,711 | 161,548 | 510.2 M | 116,248 | 141,120 | 474 |

- Large against vbcc `-O0`, all on: create −19.7%, lookup +2.8%, run −19.4%, mkfs −8.5%; liboofs's code +20.6%,
  stack +2 bytes. (On main: +0.8%, +4.2%, +1.6%, −3.9%.) The create target is met; lookup's isn't.
- The large image is 169,123 bytes: 27,485 under the harness's $30000 (196,608), from main's 28,013.

### The profile, large, all on

`oofs_crc32c` 26.3% (from 38.7% on main), bank 0 (the runtime and the ROM) 20.4%, `oofs_tx_end` 10.2% (log.c's static
functions under it), `oofs_crc32` 8.3%, `oofs_nd_off` 5.0%, `oofs_bt_read` 3.5%, `oofs_get16le` 3.4%,
`oofs_nd_len` 2.1%. crc32c's loop is now 28 instructions a byte: what is left is the table's high word kept on the stack
(`phx` … `eor 1,s` … `ply`) and a `tay; txa; … tya; sta r4; txa; sta r4+2` that STX would shorten. Lookup's time is
in small functions with no loop (`nd_off`, `get16le`, `nd_len`), which this step doesn't touch, and in the
runtime's helpers in bank 0.

### Tests

- New, in both models but `large/promstep.c`: `test/oocc/c/promote.c`, `test/oocc/c/promjmp.c` (with
  `#include <setjmp.h>`: the library's suites only), `test/oocc/large/promstep.c` (the large harness: 44 tests now),
  and `test/oocc/irq/` (spec 8's stub, the handler with its own direct page, under run816 `--irq` every 100,000
  cycles, in ci/check.sh plain and `-O`). irqdp.c checks the uninterrupted result against the host's (gcc, 32-bit
  unsigned) as well as the interrupted one against it, so a value lost in a call fails without an interrupt too.
- Seen to fail with `-O`, each against a scratch copy broken one way (then put back, and all passing again):
  - the entry saving Y, not the register (`phy` without its `ldy`): promote.c 1 (both models), promjmp.c 1, irq/
    254 (small) and 4 (large);
  - the low word not put back at the RTL: promote.c 1, promjmp.c 1, irq/ 4; promote.c with its check 4 (the
    return from inside a loop) run first: 254 (small), 4 (large);
  - the TSC refusal gone: promote.c 5 (the addressed local);
  - a call's argument window ignored: promote.c 254 (check 6's frame);
  - a stacked long or pointer argument copied in by its low word only: promstep.c 254, irq/ 4;
  - the setjmp refusal gone: promjmp.c 3;
  - the library's longjmp not putting `r4`-`r7` back: promjmp.c 1 (both models);
  - irq/'s stub sharing D (built in, every run): 1, both models.
  - Not caught: the return's labels left on the RTL. No compiled function has a label on its RTL (each has one
    RTL, and the epilogue's label is on its frame's cleanup, before the restore), so the move never acts; it is kept
    for code that would.
- Unchanged elsewhere: the 6502's output, plain and `-O`, and native plain output in both models, over test/val,
  test/ref, test/misc and test/oocc (444 and 439 files), against main's compiler: identical. `-O` with PromoteSlots
  off: identical (with every new name off too).
- The suites, both models, plain and `-O` (test/oocc/run.sh 54 each, val 290 and 286, pdclib 150 and 154 small,
  150 large, ref 54, misc 20, split, the OO-2 library, large/run 44, free 2, irq 2): all passed. diff.sh, both
  models: 2000 agreed each. **Correction (review F1):** that, and the long differential first cited here (small
  733001-738000, 5000 agreed; large 738001-743000, 4999 and seed 741379, below), didn't reach this unit: none of
  their programs promoted. Seed 741379 didn't build, plain and `-O` alike: a front-end fault main's compiler has too,
  in both models and for the 6502 (`(a + 4)[1UL - 2]` on a `const unsigned a[8]` gives the operand
  `_a+8589934598`, which ca65 refuses: the unsigned long index scaled past 32 bits; UPSTREAM-BUGS.md).
- **The promote programs (review F1).** `python3 -I test/oocc/gen/gen.py SEED promote`: each function's array
  static, no char types (the struct's char members ints), and some loops counting a long down, `while (c0--)`,
  across the low word's borrow and out at 0. The default's programs are unchanged for every seed. diff.sh runs its
  first `OOCC_DIFF_PCOUNT` seeds (half its count by default) again in this mode, so in every gate, both models,
  `-O`; and fails if under half of them promote (a STY to `r4`-`r7` in the `-O` build).
  - Promotion, 300 programs (seeds 1001-1300), `-O`: 617 of 749 generated functions and 290 of 300 programs in
    both models, from 0 of 752 and 0. In the gates' runs: 984 of 1000 (small, 1001-2000) and 243 of 250 (large,
    3001-3250) programs.
  - RegTrack (step 1 of the r0 stage, merged in cf2407be9), counted with PromoteSlots off both ways, RegTrack on
    against off, over the same 300 seeds: the default's programs did reach it (it changed 644 of 752 generated
    functions, 5,495 instructions fewer, small; 656 and 7,288 large); the promote programs reach it a little more
    (665 of 749, 7,429 fewer, small; 665 and 7,514 large). So RegTrack's deletions were tested before, and are
    still.
  - Seen to fail: a PromoteSlots restore deleted (the low word's STY at the RTL) in a scratch copy, 400 seeds (200
    promote), both models: 107 of the 200 promote programs differ, and the promotion count guard fails too (the
    default's 400: all agree). DecLong without its borrow (the `dec X+2` on the low word's 0): not caught, as the
    generated countdowns seldom take the form DecLong matches (about 1 program in 100; the rest keep the test by
    PHP/PLP). So `test/oocc/c/promote.c` check 9 counts a long down from 65538: DecLong without its borrow hangs it
    (254, both models). Each put back, all passing again.
  - The long run, fresh seeds, both modes 3000 each: small 770001-773000, 3000 and 2998 agreed, 2937 promoted;
    large 773001-776000, 2999 and 2999 agreed, 2925 promoted. No disagreement. The 4 that didn't build, plain and
    `-O` alike, are the constant-index fold of UPSTREAM-BUGS.md: p771389 and 775437 the long index (`_a2+17179869192`,
    `_a1+17179869192`), p771482 and p773846 the wrapped one (`_a0+131076`, `_a2+131076`).
- irq/ (review F2): three stubs a model, 4 runs in a pass (the must-fail is no pass): its own page; SHARED_D, which
  must fail (1); SHARED_D with SAVE_R03, keeping `r0`-`r3` only, which must pass. With `-O` a handler that changes
  `r7` and doesn't put it back fails the third (1, both models) and passes the first.
- `libsrc/native816` and the runtime use nothing in `$10`-`$1F` (only `asminc/oocc816.inc` names `r4`-`r7`); setjmp
  was the one place that had to change.

- Gates, at 49026c7cf: `ci/check.sh` "oocc ci PASSED: 49026c7cf on aarch64", 259 s; `ci/remote.sh` on the x86-64 build host
  "oocc ci PASSED: 49026c7cf on x86_64", 297 s.
- Gates after the review's fixes, at 44b92d196: `ci/check.sh` "oocc ci PASSED: 44b92d196 on aarch64", 298 s;
  `ci/remote.sh` on the x86-64 build host "oocc ci PASSED: 44b92d196 on x86_64", 307 s. Their differentials: small 2000 agreed,
  promote 1000 agreed, 984 promoted; large 500 agreed, promote 250 agreed, 243 promoted; irq 4 passed, plain and `-O`.

### For oodos (a note through the owner, before the merge)

Draft:

> oocc's `-O` now keeps values in `r4`-`r7`, `$10`-`$1F` of the direct page D points at while C runs. They are
> callee-saved, as spec/abi-65816.md section 5 always said: compiled code saves and puts back any it uses, and
> expects any code it calls to keep them. Checked against oodos fb60b5c (read-only):
>
> - **Nothing in oodos's assembly needs a change today.** Its C is built by vbcc, and the boundaries are clean: the
>   kernel's entries into C (`kernel/fs.s`'s `ofs_enter`; the program start, `oodos2/lib/crt816.s`) and the far
>   entries C calls (`bkf_*` in `kernel/blk.s`, `kf_alloc`, `kf_own`, `kf_free` in `kernel/fs.s`, `ktf_time` in
>   `kernel/rtc.s`, `OS_CALL`'s `os_entry`) all move D to the kernel's own page (`OS_DP`) and back with PHD/PLD, so
>   they never write the C's page. The thunks in `oodos2/fs/head.s` (`_kb_*`, `_kt_time`, `_kp_*`) touch no direct
>   page. `oodos2/lib/oscall.s` uses `r0`-`r3` (`$00`-`$07`, vbcc's) and `dpfix.s`'s `___fmvn` `r30` (`$3C`).
> - **If oodos's C is ever built by oocc:** vbcc's pseudo-registers are laid out differently (`crt816.s` and
>   `head.s` define `r0`-`r31` from offset 0, two bytes each, so oocc's `$10`-`$1F` are vbcc's `r8`-`r15`, which vbcc
>   code treats as its own scratch: oscall.s says "r0-r15 the callee's to use"). vbcc and oocc objects must not
>   share a direct page: a vbcc function called from oocc code would lose the caller's `r4`-`r7`. And `oscall.s`,
>   `dpfix.s` and `head.s`'s zpage would be rewritten for oocc's convention anyway (`r0`-`r3` four bytes each).
> - **Assembly that calls C, or that C calls, with D at a C page** must keep `$10`-`$1F`, or not use them. An
>   interrupt handler in C needs its own direct page (spec 8's stub), as before.
> - **`jmp_buf` is 24 bytes now** (was 8): setjmp keeps `r4`-`r7`. Code built against the old `<setjmp.h>` must be
>   rebuilt with the new library.
> - `ofs_enter` re-entered while the C runs (`ofs_busy`) runs the nested C on the same page: fine, a nested call
>   like any other.

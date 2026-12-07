# Step 3 of the r0 stage: values kept in the direct page across a loop — plan

The owner, 2026-12-07: "go step 3". This is the step plans/r0-pointer.md left for a unit of its own ("a loop's
pointer kept in `r0`"), after steps 1, 2 and 4 merged (cf2407be9). Tier `undeployed`, class `behaviour`. One branch
(`perf/r0-loop`), both gates (x86-64 on ren), and one adversarial review.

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

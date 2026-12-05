# C3(d): a template's short branch out of range, unoptimised — plan

Found by C3(c)'s reviewer (plans/c3-optimiser.md, "Logged, not this unit's"): without `-O`, a program can fail to
assemble with ca65's "Range error" on a short branch. `-O` hides it: its last step settles every branch's size.
The owner: "go" (2026-12-05), after C3(c) merged.

Tier `undeployed`, class `behaviour`. The 6502 output unchanged.

## What it is (2026-12-05, main a9be1f6fb)

400 random programs (the reviewer's generator), unoptimised: 27 range errors, all one kind, the sign extension of
an int to a long (`n816_*`'s `Extend`: `cmp #$8000; bcc L; ldx #$FFFF; L:`) as the conversion of a `?:`'s true
branch:

    long r = c ? i : l;         /* i an int, l a long */

cc65's `?:` (expr.c, `hie_quest`) generates the true branch's conversion last, after the false branch, and moves it
back in front of the true branch's `jmp` to the end (`MoveCode`). The conversion's last thing is the label `L`,
still pending when the code moves, so it attaches to the next insn generated: the first after the whole `?:`, where
the `jmp` goes too. So this code is right (the branch skips the `ldx #$FFFF` and the `jmp`, to the same place), but
the branch reaches over the whole false branch, which can be more than 127 bytes. (Not so when the true branch
ends in a label of its own: review F1, below.)

Checked, and right: every pair of integer types in a `?:` (36, values of both signs, both branches); a `for`'s
increment, which is moved too, ending in a comparison's label (it attaches to the loop's `jmp` back). cc65's other
moves (a `while`'s condition, a `switch`'s dispatch) end with a jump, not a label.

## Questions for the owner (2026-12-05)

1. **The fix.**
   - (a) A branch-size step that always runs natively, after the optimizer or in its place: without `-O` it only
     lengthens a branch out of reach (a `bcc` becomes `jcc`, which ca65 makes `bcs *+5; jmp`; a `bra`, a `jmp`),
     repeated until nothing grows, so every other insn of the unoptimised code stays as it is; with `-O`, C3(c)'s
     settling as now.
   - (b) `Extend` without a branch (`asl a` to get the sign into C, then `lda #0; adc #$FFFF; eor #$FFFF` for X):
     7 insns for 4, slower on every widening; and any later template ending in a label could do the same again.
   - (c) `hie_quest` natively places the true branch's conversion before its `jmp` without moving code: a change
     to cc65's front end for one back end.

   **Recommended: (a).** A branch's size is the assembler's concern, not an optimisation: ca65 doesn't choose it, so
   the compiler must, with or without `-O`. It covers any template's short branch, now or later, and changes the
   unoptimised code only where it wouldn't assemble. (Review F3: or where an estimate puts a branch at 126 or 127,
   which ca65 would take: 13 of 363 random programs, harmless.)
2. **Tests.**
   - (a) A test in `test/oocc/c/` with a `?:` whose true branch widens an int and whose false branch is longer than
     a short branch reaches, run both ways by run.sh (it fails to assemble today, unoptimised); and the
     unoptimised run of the reviewer's generator over a few hundred seeds once, by hand, recorded here.
   - (b) As (a), and the generator kept in the repository and run by the gate on a fixed set of seeds.

   **Recommended: (a).** The fix is small and its one test reproduces the only kind seen; the generator's run is
   evidence for this unit. Keeping it in the gate is worth its own decision (it found C3(c)'s F1 too), not a rider
   on this fix.

The answers are recorded verbatim below before code.

## The owner's answers (2026-12-05)

> as recommended

1. (a): a branch-size step always runs natively: without `-O` it only lengthens a branch out of reach, until
   nothing grows; with `-O`, C3(c)'s settling as now.
2. (a): a test in `test/oocc/c/` reproducing the `?:` case, run both ways by run.sh; the reviewer's generator run
   unoptimised over a few hundred seeds once, recorded here. Whether to keep the generator in the gate is a
   decision of its own.

## Progress (2026-12-05)

- `FitBranches816` (`src/cc65/codeopt816.c`), run by `codeopt.c`'s RunOpt natively without `-O` (with it,
  RunOpt816 as before): a BRA out of a short branch's reach becomes a JMP, a short conditional branch its long
  form, repeated until none grows. The bound is coptjmp.c's, +-125 bytes of estimated size.
- The unoptimised code is otherwise the same: test/val, test/ref, test/oocc/c and liboofs (377 files) compile to
  the same code as main's compiler (a9be1f6fb), comments aside; none of them had a branch out of reach.
- `test/oocc/c/condwiden.c`: a `?:` whose true branch widens an int (both signs, -32768) and whose false branch is
  some 400 bytes; run.sh runs it both ways. Main's compiler fails to assemble it ("Range error (411 not in
  [-128..127])").
- The reviewer's generator, seeds 1-400, unoptimised: 27 failed to assemble on main, none now. Seeds 1001-1300,
  each built unoptimised and with `-O` and run: all 300 build, and agree in output and exit code.

## Review round 1 (2026-12-05, at 3f670c5ce): the owner's disposition

> as recommended

The reviewer found the fix sound (sizes never below ca65's for the compiler's code over some 520,000 insns;
`bvc`/`bvs` made long right; the 6502's output the same over 750 compiles; seeds 5001-5400 all build and agree
both ways, 37 of them didn't assemble on main) and, in the same mechanism, a wrong-code bug there before it, which
this plan had called right.

- F1 fixed (major, on main and upstream): a `?:` whose true branch ends in a label (`!x`, `x && y`, `x || y`,
  `a < b`, a nested `?:`) and is widened to a long: the conversion was moved in front of the true branch's jump,
  but the label stayed on the jump, so a path through it skipped the conversion and X kept what it had. Natively
  `MoveTrueCvt` (`expr.c`) moves the jump's labels onto the conversion's first insn. `test/oocc/c/condlabel.c`
  (each case after a call leaving X at $1234) fails on main both ways (1) and passes here; the 6502 has it too
  (sim65: 3), left as upstream has it, in UPSTREAM-BUGS.md. The 377 files of the corpus compile as before: none
  has the pattern.
- F2 documented: the sizes are estimates that inline assembly can exceed (a 6502 zero-page name, absolute
  natively; a number above $FFFF without `f:`), so a branch around it may still be refused by ca65: an error,
  never wrong code; `-O` the same (FitBranches816's comment).
- F3 fixed: the wording above; a branch at 126 or 127 by estimate is made long too.

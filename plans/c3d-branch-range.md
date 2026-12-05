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
the `jmp` goes too. So the code is right (the branch skips the `ldx #$FFFF` and the `jmp`, to the same place), but
the branch reaches over the whole false branch, which can be more than 127 bytes.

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
   unoptimised code only where it wouldn't assemble.
2. **Tests.**
   - (a) A test in `test/oocc/c/` with a `?:` whose true branch widens an int and whose false branch is longer than
     a short branch reaches, run both ways by run.sh (it fails to assemble today, unoptimised); and the
     unoptimised run of the reviewer's generator over a few hundred seeds once, by hand, recorded here.
   - (b) As (a), and the generator kept in the repository and run by the gate on a fixed set of seeds.

   **Recommended: (a).** The fix is small and its one test reproduces the only kind seen; the generator's run is
   evidence for this unit. Keeping it in the gate is worth its own decision (it found C3(c)'s F1 too), not a rider
   on this fix.

The answers are recorded verbatim below before code.

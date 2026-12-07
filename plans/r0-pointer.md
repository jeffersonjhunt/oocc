# The r0 pointer stage: closing the large model's gap to vbcc — plan

The owner, 2026-12-07: "lets do the r0 pointer stage after the code split to close the gap to vbcc", then "go r0".
This follows the code split and oodos's asks 1 and 2, both merged. Tier `undeployed`, class `behaviour`. One branch
(`perf/r0-pointer`), both gates (x86-64 on ren), and one adversarial review.

## Why

C4(e) left oocc's large model behind vbcc `-O0` (vbcc's own large data model) on the S1 trial (plans/c4e-large-speed.md):

| | vbcc `-O0` | oocc large | oocc vs vbcc |
|---|---|---|---|
| 4 KB create (cycles, median) | 5,431,967 | 5,866,458 | +8.0% |
| mkfs | 2,987,480 | 2,947,579 | −1.3% |
| lookup | 184,967 | 204,383 | +10.5% |
| whole run | 680 M | 740.0 M | +8.8% |
| liboofs code (bytes) | 123,749 | 158,766 | +28.3% |

C4(e)'s profile named the causes still left. Today's `-O` output (main 6be653868) shows them plainly:

- **A pointer argument is rebuilt into `r0` for every access.** `n->a + n->b + n->c` reloads `n` from the stack into
  `r0`/`r0+2` three times, 8 instructions each, though nothing between the accesses changes `n` or `r0`. The same
  happens in liboofs's `get16le`, `nd_off` and `bt_read`.
- **A constant subscript is added to the pointer instead of going in Y.**
  - `p[1]` is compiled as `lda 3,s; clc; adc #1; sta r0; stx r0+2; lda [r0]`.
  - A struct member at a constant offset already gets `ldy #2; lda [r0],y`.
  - `[r0],y` adds Y across the full 24 bits, and an object never crosses a bank (9.3), so the two forms reach the
    same byte.
- **Loops reload their pointer every time round.** In a CRC loop, `*p++` steps only the low word (C4(e)), but `p` is
  still copied from the stack into `r0` on every iteration.
- **Other waste seen on the way:**
  - `x << 8` on an int is eight `asl a` (16 cycles) where `xba; and #$FF00` does it in 5;
  - the CRC loop's `n--` test goes through `php`/`plp`.

## The work

Measured one change at a time on the S1 trial, in both models. Each change is kept only if it gains, as in C3 and
C4(e).

1. **A pass that knows what `r0` and `r1` hold** (native `-O`, codeopt816.c).
   - It tracks, through each function, which stack slot or static each pseudo-register's two words were last loaded
     from. It adjusts for the stack pointer's moves (`pha`, `ply`, `tsc`/`tcs`), and deletes a reload of the same
     value while nothing has changed it.
   - Whatever might change the value or the register forgets it:
     - a store to the slot;
     - a store through any pointer (`[r0]`, `[r1]`, long or indirect), since a parameter's address can be taken;
     - a call;
     - a label (a join point);
     - a write to the register;
     - any instruction the pass doesn't understand.
   - When the pass is unsure, it keeps the reload.
2. **A constant subscript in Y.** `p[k]` and `*(p + k)` with constant `k` load through `ldy #k; lda [r0],y` (and the
   small model's `(r0),y`), the same as a struct member. This is a codegen change, in both models.
3. **The loop's pointer** (question 1): `p` kept in `r0` across a loop's iterations, only if (1) and (2) leave the
   gap open.
4. **The other waste** (question 3): `xba` for shifts by 8, and the `php`/`plp` round a decrement's test. Each is
   measured on its own.

The 6502's output is unchanged. The small model's `-O` output changes wherever the same waste appears there, on
purpose, as FarPointer's did. `OOCC_OPT816_OFF=<step>` turns each new step off, so main's output can be had for
comparison.

## Tests

- **Correctness first:**
  - the suites in both models, plain and `-O`;
  - the differential suite (test/oocc/diff.sh) in both models with `-O`;
  - one long differential run over a fresh range of seeds, beyond the gate's 2000, once, before the review.
- **New checks in test/oocc/c (both models), each seen to fail against a broken pass:**
  - a pointer parameter whose address is taken and changed through that address between two accesses;
  - a pointer changed by a call between two accesses;
  - a pointer reloaded after a label reached from two paths with different values;
  - `r0` overwritten by a far store between two accesses;
  - a stack-relative slot whose offset moves with a `pha` between the two loads;
  - `p[k]` at the object's last byte, and at an object ending at a bank's second-last byte (the large harness's
    bank 2).
- **No change elsewhere:** the 6502's output is identical. Plain (non `-O`) native output is identical except for
  step 2. `OOCC_OPT816_OFF` of the new steps gives main's `-O` output.

## Figures

The S1 trial in both models, before and after each change, beside vbcc `-O0`, with the large image's margin under
the harness's $30000 limit. Recorded in Progress.

## Not this unit

- A general register allocator.
- `far` pointers.
- Static data past 64 KB.
- oodos's asks 3–5. They come next, in the owner's order.

## Questions for the owner

1. **How far to go.**
   - (a) Steps 1, 2 and 4, then stop, with the figures, wherever they land.
   - (b) The same, and then step 3 (a loop's pointer kept in `r0`) only if the large create is still above vbcc's.
     Step 3 is the start of a register allocator: larger, and riskier.

   **Recommended: (b), with step 3 only after you've seen the figures.** I'd come back to you with the numbers after
   1, 2 and 4, and step 3 is planned then, if it's still wanted.
2. **The target.**
   - **Recommended:** the large create and lookup at or below vbcc `-O0`'s (5,431,967 and 184,967 cycles), and the
     whole run within 2% of vbcc's.
   - A target, not a gate, as in C4(e): the unit ends with the figures either way.
3. **The waste that isn't about `r0`.** `xba` for shifts by 8, and `php`/`plp` around a decrement's test.
   - **Recommended:** include them, each measured and kept only if it gains. They're small, they sit in the same
     loops, and doing them now keeps the figures honest about what `r0` alone bought.
4. **The small model.** Steps 1 and 2 also apply there (`(r0),y`).
   - **Recommended:** in both models, with the small model's `-O` output changing on purpose, and its figures
     recorded too.
   - Keeping the small model out would mean two code paths for the same waste.

Say "as recommended", or answer by number. The answers are recorded below, verbatim, before any code.

## The owner's answers (2026-12-07)

"as recommended"

1. (b): steps 1, 2 and 4, then the figures to the owner; step 3 (a loop's pointer kept in `r0`) planned only then,
   if the gap is still open.
2. Target: the large create and lookup at or below vbcc `-O0`'s (5,431,967 and 184,967 cycles), the whole run within
   2% of vbcc's. A target, not a gate.
3. The waste not about `r0` (`xba` for shifts by 8, `php`/`plp` round a decrement's test) included, each measured and
   kept only if it gains.
4. Both models; the small model's `-O` output changes on purpose, its figures recorded too.

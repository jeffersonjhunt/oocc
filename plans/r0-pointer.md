# The r0 pointer stage: closing the large model's gap to vbcc — plan

The owner, 2026-12-07: "lets do the r0 pointer stage after the code split to close the gap to vbcc", then "go r0".
This follows the code split and oodos's asks 1 and 2, both merged. Tier `undeployed`, class `behaviour`. One branch
(`perf/r0-pointer`), both gates (x86-64 on the build host), and one adversarial review.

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

## Progress

Each change was measured alone with the S1 trial (`test/oo2/s1.sh`) in both models, against main 6be653868: the
branch's compiler with every other new step off (`OOCC_OPT816_OFF`), the libraries rebuilt with the same. With all
of them off the trial's figures are main's to the cycle. "create" is a 4 KB create's median, in cycles; "image" is
the S1 image's bytes.

Which main each "before" figure is from (review F4): the "before" rows here, and the Why section's "oocc large" column
but its liboofs code, are main 6be653868's own S1 runs (liboofs code 158,857 bytes, large). The Why section's 158,766
is C4(e)'s figure, from its own main, before the code split. The profile's 691.5 M (below) is a run of its own, the
image built with labels kept and its PC sampled, not the S1 trial's 690.8 M.

1. **Step 2: a constant subscript in Y. Kept.** commit 07ef7ae21, tests 131fda790
   - `p[k]` and `*(p + k)`, `p` a pointer to a non-array and `k` a constant from 0 to $7FFF, keep `k` as the
     element's offset (the expression's IVal), so the load or store is `ldy #k; lda [r0],y` (small: `ldy #k` on the
     pointer's own index form), not an add to the pointer. In the large model `&p[k]` and `&p->m` add on the low
     word (CF_PTRLOW), as `p + i` does since C4(e). A negative `k` is added to the pointer as before.
   - The one change to plain (non `-O`) native output. `OOCC_OPT816_OFF=ConstIndex` gives main's plain output.
   - Gain: large create 5,866,458 to 5,847,312 (−0.3%), image −2,826 bytes; small create 5,294,035 to 5,268,101
     (−0.5%), image −1,041.
   - Tests: `test/oocc/c/constidx.c` (both models) and `test/oocc/large/constedge.c` (objects ending at $02FFFE, in
     bank 2 as ptrstep.c does, and $03FFFE). Plain and `-O`, they failed against:
     - a negative `k` kept as the offset, wrapped to 16 bits: constidx fails at 5, constedge at 3;
     - the constant kept unscaled: constidx fails at 2;
     - FarLoad through DBR, `(r0),y`, not `[r0],y`: constedge fails at 22.
2. **Step 1: RegTrack, what the registers hold. Kept.** commit 440f5ccd7, test 7c0df8865
   - A `-O` pass (both models) numbering the values in A, X, Y, r0–r7 (a word at each byte) and up to 64 stack
     slots (keyed by offset less the bytes pushed since the function's start). A store of a value already where it
     goes is deleted; so is a load or transfer of one already in its register, where N/Z is dead and A is 16-bit.
   - It forgets the memory it knows on any other store or read-modify-write; everything at a label, call, return,
     unconditional branch, TCD/PLD/PLB, and any instruction it doesn't model; the slots at TCS. A function with a
     SEP other than #$20, a REP other than #$20/#$30, XCE, or a PHP, label or branch while A is 8-bit, is left alone.
   - Gain: large create to 5,772,227 (−1.6%), lookup 204,383 to 198,168, image −5,079; small create to 5,237,209
     (−1.1%), image −3,166.
   - Test: `test/oocc/c/regtrack.c` (both models). With `-O` it failed against:
     - stores through a pointer forgetting nothing: 1 (large);
     - calls forgetting nothing: 2 (large);
     - labels forgetting nothing: 3 (both models);
     - pushes and pulls not moving the slots' keys: 6 (both);
     - the far store: guarded twice (its `sta [r0],y` forgets, and its `sta r0` renumbers r0). With stores through a
       pointer forgetting nothing and a pseudo-register keeping its number at a store, it fails at 1, and at 4 with
       check 1 taken out (large).
     Checks 1, 2 and 4 fail only in the large model: in the small model the pointer they reload is held in Y, which
     the store through a pointer or the call between changes anyway, so the reload stays whatever the pass knows.
   - Review F2 (70a4b8cb1): checks 7 and 8, a local whose address is taken, saved (`t = v`), changed through its
     address (`*pv = 9`) and stored again from the copy (`v = t`), its address from `&v` (7) and from a call (8).
     Against a store through a pointer (`sta (1,s),y`) forgetting nothing, the file fails at 7 in the small model
     and 1 in the large; 7 and 8 each fail alone (the checks before taken out) in both models.
3. **Step 4a: ShiftEight, `xba` for shifts by 8. Kept.** commit 2c23e39e6
   - The first eight of eight or more `asl a` (or `lsr a`) become `xba; and #$FF00` (`xba; and #$00FF`), the rest
     kept; with exactly eight, only where C is dead after.
   - The arithmetic right shift's form (`cmp #$8000; ror a` eight times) was dropped: no site in S1.
   - Gain: large create to 5,847,713 (−0.3%), image −130; small create to 5,270,708 (−0.4%), image −266.
   - Test: `test/oocc/c/shift8.c` (both models). With `-O` it failed against the shifts past eight dropped (1) and
     the masks swapped (1). Its C guard isn't seen failing: no template reads C after a shift.
   - Review F5 (c74e21734): only where A is known 16 bits wide (AWidths, with UnreadPush). No `asl a` run in the
     compiler's code is 8 bits wide, so the gate changes no output over the corpus and has no failing test.
4. **Step 4b: KeepTest, the test across a decrement in Y, not P. Kept.** commit 33f6d2c4f
   - `php ... plp; beq/bne/bmi/bpl` becomes `tay ... tya`, the n,s operands between one less, where N/Z is set from
     A on every path in, nothing between touches Y or the stack, and A, Y and C are dead after (a liveness walk that
     follows loops, as RegsDead can't prove Y dead in one).
   - Gain: large create to 5,824,835 (−0.7%), image −126; small create to 5,252,412 (−0.8%), image −262.
   - Review F5 (c74e21734): only where A is known 16 bits wide at the PHP (AWidths). No output changes over the
     corpus: the compiler never keeps a test with A 8 bits wide.
   - Test: `test/oocc/c/keeptest.c` (both models). With `-O`, the n,s between left as they were: a crash (255) in
     the small model, a hang (254) in the large. Its other guards aren't seen failing: none of the 150 PHP-PLP
     stretches in the suites' and S1's `-O` code touches Y or is followed by a read of A, Y or C.
5. **Found on the way: UnreadPush, a word pushed and pulled again unread. Kept.** commit 70c6d858b
   - The profile after 1–4: crc32c's `(crc ^ *p++) & 0xFF` pushes all of `crc` (`phx; pha`), reads only the low word
     (`eor 1,s`), and pulls the high word into X to drop it (`plx; plx`). A pushed word (PHA, PHX, PHY) pulled again
     (PLA, PLX, PLY) with nothing between touching it, and no label, branch, call, return, TSC or TCS, goes, push
     and pull, the n,s above it two less, where the pull's register and N/Z are dead after.
   - Gain: large create to 5,692,303 (−3.0%), image −739; small create to 5,120,249 (−3.3%), image −1,011.
   - Test: `test/oocc/c/unreadpush.c` (both models; large/run.sh now 42 tests). With `-O` it failed against the n,s
     above left as they were (1), the word removed though an operand reads it (1), and the pull removed though its
     register is read after (7 small, 6 large).
   - **Review F1 (critical, wrong code), fixed in c74e21734.** As first made it counted every PHA as two bytes. A
     char local given its value is pushed with A 8 bits wide (`sep #$20; pha; rep #$20`), one byte; the pass paired
     that PHA with the epilogue's 16-bit PLY, deleted both, and left S a byte off (255 in both models). Now
     AWidths gives each entry's width of A, or none where it isn't known (any SEP but #$20, REP but #$20/#$30,
     XCE; a PHP, PLP, call or return while 8 bits; an 8-bit stretch entered or left by a branch, its own loop
     allowed); UnreadPush takes only a 16-bit push and stops at a SEP, a REP or an 8-bit entry. unreadpush.c's
     checks 8 and 9 are the review's shapes; with `-O` they crash (255) in both models against 7f251a77e's
     compiler. The S1 figures don't move (create 5,692,303 large and 5,120,249 small, alone; all on as below), and
     the `-O` output over the 800-compile corpus is the same but for unreadpush.c.
   - The audit of the other counts of pushed bytes in the new steps: RegTrack counts an 8-bit PHA or PLA as one byte
     (its own width tracking, in functions RTFollows passes); KeepTest refuses any push or pull between its PHP and
     PLP; ShiftEight and step 2 count none.

Not this unit's, seen on the way: the long differential's 4 large seeds that don't assemble (below) are
UPSTREAM-BUGS.md's wrapped constant index, the same with main's compiler.

Checks on the whole branch:

- The 6502's output: identical over 1,124 compiles (`-t sim6502`, plain, `-O`, `-Oirs`).
- `OOCC_OPT816_OFF=ConstIndex,RegTrack,ShiftEight,KeepTest,UnreadPush`: `-O` native output is main's (800
  compiles). `OOCC_OPT816_OFF=ConstIndex`: plain native output is main's.
- The suites in both models, plain and `-O`; diff.sh in both models with `-O` (seeds 1001–3000), after each step.
- The long differential, once, `-O`, on fresh seeds: small 710001–715000, 5,000 agreed; large 715001–720000, 4,996
  agreed, and 4 (715834, 715982, 718145, 719666) didn't assemble, both plain and `-O`, with main's compiler too:
  `lda a:_a0+4294967298` and the like, UPSTREAM-BUGS.md's wrapped constant index. No mismatch.
- After the review's fixes, a second long differential, `-O`, on fresh seeds: small 720001–725000, 4,997 agreed and
  3 (720304, 723739, 724959) didn't assemble; large 725001–730000, 4,998 agreed and 2 (725061, 728778) didn't
  assemble. All 5 fail the same way with main 6be653868's compiler (the wrapped constant index). No mismatch.

What the profile still shows (PC sampled every 1,000 cycles, scratch tooling as C4's), large, all on, 691.5 M:

- crc32c, 38.7%. Its loop still copies `p` from the stack into r0 every time round (step 3), and keeps `crc` on the
  stack, copied through r1 to take its bytes.
- bank 0, 16.2%: the harness's device code, not oocc's.
- log.c's `desc_build` (4.6%) and `overlay_run` (2.4%); crc32 (7.8%); nd_off (4.2%), bt_read (3.3%), get16le
  (2.8%).
- A store through a pointer forces the next reload, as it must. Knowing which locals have their address taken
  would let a store through a pointer keep the slots; not tried.

### Figures

S1 trial figures, from cycles at 10.227 MHz. "create" is a 4 KB create's median.

| | create | mkfs | lookup | whole run | liboofs code | image | stack |
|---|---|---|---|---|---|---|---|
| vbcc -O0 | 5,431,967 | 2,987,480 | 184,967 | 680 M | 123,749 | | 581 |
| small, before | 5,294,035 | 2,837,503 | 172,782 | 670.4 M | 118,971 | 144,222 | 430 |
| small, after | 4,919,883 | 2,766,129 | 163,701 | 625.6 M | 114,991 | 139,666 | 430 |
| large, before | 5,866,458 | 2,947,579 | 204,383 | 740.0 M | 158,857 | 177,981 | 531 |
| large, after | 5,473,326 | 2,870,002 | 192,696 | 690.8 M | 149,247 | 168,595 | 531 |

- Large, against vbcc -O0: create +0.8% (was +8.0%), lookup +4.2% (was +10.5%), whole run +1.6% (was +8.8%). The
  whole run meets the target; the create and lookup are still above it.
- Large: create −6.7%, whole run −6.6%. Small: create −7.1%, whole run −6.7%.
- The large image's margin under the harness limit ($30000, 196,608 bytes) went from 18,627 bytes to 28,013.

## The owner's answer on step 3 (2026-12-07)

"as recommended": steps 1, 2 and 4 (with UnreadPush) are reviewed and merged as they stand. Step 3, a loop's pointer
kept in `r0` across iterations (crc32c is 38.7% of the large run), is planned as a unit of its own next.

## The owner's answers on the review (2026-12-07)

"as recommended"

- **F1 (critical, wrong code): fixed.** OptUnreadPush counted every PHA as 2 bytes; a PHA with A 8 bits wide (an
  initialised char local, `sep #$20; pha; rep #$20`) pushes 1. Paired with the epilogue's 16-bit PLY, both were
  deleted and the stack left a byte off, so RTL went astray (255 in both models). The pass now knows M's width, and
  the shapes are in unreadpush.c.
- **F2: fixed.** regtrack.c gains the reviewer's shape (a local's address taken, the local changed through it, then
  stored again from a saved copy) and a call variant, both models; the "can't fail in the small model" note is
  reworded.
- **F5: fixed.** ShiftEight and KeepTest run only where A is known 16 bits wide.
- **F3: documented.** spec/abi-65816.md 9.5: a constant subscript or member offset is added across 24 bits by Y.
- **F4: documented.** Progress says which main each "before" figure came from.

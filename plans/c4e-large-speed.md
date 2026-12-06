# C4(e): the large data model's speed: static arrays by name, pointer steps on the low word — plan

The owner's go, 2026-12-06: "go", the first of the two units ordered after C4 (plans/c4-large-data.md, "The owner's
answers on the C4(d) review"): the large model's indexing of static arrays by a computed value, before the
code-splitting unit. Tier `undeployed`, class `behaviour`: one branch (`perf/c4e-large-speed`), both gates, one
adversarial review.

## Why

C4(d)'s S1 trial in the large model, against vbcc `-O0` (its own large data model) and oocc's small model:

| | vbcc `-O0` | oocc small | oocc large |
|---|---|---|---|
| liboofs's code (bytes) | 123,749 | 119,171 | 171,566 |
| a 4 KB create (median) | 5,431,967 | 5,321,742 | 7,230,644 (+33.1%) |
| the whole run | 680 M | 674 M | 912 M (+34.1%) |

About three quarters of the large run's 238 M extra cycles are in liboofs's `bytes.c` (the CRCs). The cause, found
by C4(d)'s profile and confirmed by its review: in the large model `crcc_table[(crc ^ *p++) & 0xFF]` widens the
index to a long, shifts it in `r1`, adds the table's 24-bit address, stores it to `r0` and reads twice through
`[r0],y`, where the small model reads `lda a:_crcc_table,y`. Spec 9.4 allows `a:` through DBR for static data
reached by name, since all static data is in the data bank. The image's margin under oodos's harness (6,082 bytes)
is a second reason: the same code is larger.

## The work

1. **A static object indexed by a computed value** (an array, or a struct's array member, reached by name, `static`
   or global, read, written or compound-assigned): the index made a 16-bit offset (scaled in 16 bits: an object is
   under 64 KB and never crosses a bank, 9.3), and the access `a:sym+offs,y` through DBR, as in the small model.
   The 24-bit path stays for everything reached through a pointer.
2. **A pointer's step and an index added to a pointer on the low word only**, where 9.5 (amended) allows it: the
   same result for every C-defined case, since an object never crosses a bank and no object includes a bank's last
   byte. `p++`, `p += n`, `p + i` change the low word and keep the bank; `p - q` stays the exact long difference
   (9.5 forbids the 16-bit form).
3. Whatever else the profile then shows in the CRC loop and `log.c`/`node.c`, measured one change at a time, each kept
   only if it gains; the template-first rule of C3 ("fix the waste where it's made").
4. **The peephole pass:** C3(c)'s TableIndex was kept off in the large model (C4(b)); with (1) the large model
   produces the small model's pattern for static arrays, so whether TableIndex can be turned back on for it (its
   bound check, `OffsetBounded`, and DBR = the data bank) is examined, and enabled only if sound.

## Tests

- The suites in both models, plain and `-O`, and the differential suite in both: correctness first.
- New checks in `test/oocc/large/` (or `test/oocc/c/` in both models): static arrays of char, int, long and struct
  indexed by signed, unsigned, char and long expressions, negative within the object, at the object's last element,
  in a struct member array, read, written and compound-assigned, with the data bank not bank 0 (the harness's bank
  2), each seen to fail against a plausible mistake (the bank taken from bank 0, an index scaled past 16 bits).
- Pointer steps across an object's whole length, ending one past the end, compared, and an object that ends at the
  bank's second-last byte: seen to fail against a step that loses the bank.
- The small model's and the 6502's output unchanged (the small model's assembly for `test/oocc/c` and `test/val`
  identical), unless a change is meant for both models and is named.

## Figures and done

The S1 trial in both models, its figures before and after beside vbcc `-O0`'s; the large image's margin under the
harness. A target, not a gate: the large create at or near vbcc's. Done: both gates, the tests seen to fail, the
figures recorded here, a fresh adversarial review.

## Progress

Each change was measured with the S1 trial (`test/oo2/s1.sh`) in both models, against main 32fa67c0d. The figures
below are a create's median, in cycles.

1. **Work item 1: a static array indexed through DBR. Kept.** commit c034c3ae2
   - An element of a static object reached by name, indexed by a computed value, is now reached as
     `a:sym+offs,y` or `tay; lda a:$n,y` through DBR. Its address is `ldx #^sym; clc; adc #.loword(sym)`.
   - The index is scaled in 16 bits.
   - In the front end, the flag E_DATA_BANK marks the address; it becomes CF_DATABANK in codegen.
   - Gain: the large create went from 7,230,644 to 6,313,624 cycles (-12.7%), and the image shrank by 278 bytes.
   - compare-rev34 and compare-rev51 now fit the large model's code bank, so they came off `test/oocc/val.sh`'s
     LARGE_BIG list.
   - Test: `test/oocc/large/statidx.c` (ab396ed94). With plain and -O, it failed against these broken compilers:
     - an element's address given bank 0: fails at 8;
     - a load from bank 0: fails at 1;
     - a store to bank 0: fails at 3;
     - the index scaled in 16 bits, then widened as signed: fails at 36;
     - array plus a constant, indexed without the constant: fails at 6;
     - a long's high word stored at the wrong stack depth: fails at 3.

     A template that pulls once too few is caught by cc65's own StackPtr check, at compile time.
2. **Work item 4: TableIndex on in the large model. Kept.** commit 32861b963
   - The pattern it folds, `clc; adc #.loword(sym); tay; lda a:$n,y`, is now made only for static elements, and
     their bank is DBR.
   - Folding moves where the 16 bits wrap and changes no bank. OffsetBounded's bound covers that, as it does in the
     small model.
   - Gain: create from 6,313,624 to 6,308,509, and the image shrank by 16 bytes.
   - Test: with no bound, peephole.c fails at 51 in the large model with -O.
3. **Work item 2: pointer steps on the low word. Kept.** commit 66bab9fdb
   - These now change only the low word and keep X, the bank: `p++`, `p--`, `p += n`, `p -= n`, `p + i`, `p - i`,
     and a local array's element address.
   - This covers pointers in locals, statics, struct members and through pointers (n816_addeqind).
   - `p - q` stays the exact long difference.
   - The flag is CF_PTRLOW. It is never set for an absolute address (`ED_IsLocAbs`).
   - Gain: create from 6,308,509 to 5,982,294 (-5.2%), and the image shrank by 9,378 bytes.
   - Test: `test/oocc/large/ptrstep.c` (0692546d3). Its object ends at $03FFFE, so one past the end is $03FFFF. With
     plain and -O, it failed against these broken compilers:
     - `p + i` leaving the index's bank in X: fails at 8;
     - a stepped pointer's value given bank 0: fails at 6;
     - a local array's element address leaving X as it was: fails at 24;
     - a step through a pointer, its value used, leaving X as it was: fails at 19.
4. **Work item 3a: a far load or store at offset 0 is `[r0]`, without LDY. Kept.** commit ba5d6d018
   - Gain: create from 5,982,294 to 5,925,926 (-0.9%), and the image shrank by 1,812 bytes.
   - This is covered by the existing suites: test/oocc/large/volread.c counts `[r0]` loads.
5. **Work item 3b: a -O step, FarPointer, in both models. Kept.** commit 4a6cca428
   - `tax; (insns on A); sta r0; stx r0+2` becomes `sta r0+2; (insns); sta r0` where X is dead afterwards.
   - It changes the small model's -O output too, on purpose. With `OOCC_OPT816_OFF=FarPointer`, the small model's
     output is main's.
   - Gain:
     - large: create from 5,925,926 to 5,866,458 (-1.0%), and the image shrank by 1,274 bytes;
     - small: create from 5,321,742 to 5,294,035 (-0.5%), and liboofs's code shrank by 273 bytes.
   - Test: `test/oocc/c/peephole.c` (52). With -O it fails against a step that ignores X's liveness (fails at 52)
     and against one that stores the high word after the run (fails at 26).

What the profile still shows, large against small:

- crc32c's `*p++`: the pointer is loaded and stored as 4 bytes each time.
- get16le, nd_off, bt_read: argument pointers are rebuilt into r0 for each access.
- S1's own ramdisk `memcpy`.

Two candidates were left untried:

- a constant subscript folded into the long load's offset;
- keeping a pointer in r0 across accesses.

The second needs a pass that tracks r0, which is a larger change than this unit.

### Figures

These are S1 trial figures, from cycles at 10.227 MHz. "create" is a 4 KB create's median.

| | create | mkfs | lookup | whole run | liboofs code | image | stack |
|---|---|---|---|---|---|---|---|
| vbcc -O0 | 5,431,967 | 2,987,480 | 184,967 | 680 M | 123,749 | | 581 |
| small, before | 5,321,742 | 2,843,125 | 172,908 | 674.0 M | 119,171 | 143,999 | 430 |
| small, after | 5,294,035 | 2,837,503 | 172,782 | 670.4 M | 118,898 | 143,835 | 430 |
| large, before | 7,230,644 | 3,290,066 | 225,570 | 912.1 M | 171,566 | 190,526 | 531 |
| large, after | 5,866,458 | 2,947,579 | 204,383 | 740.0 M | 158,766 | 177,768 | 531 |

- The large create is now 18.9% faster, and 8.0% slower than vbcc -O0's. It was 33.1% slower.
- The large whole run is 18.9% faster.
- The large image's margin under the harness limit ($30000, 196,608 bytes) went from 6,082 bytes to 18,840.

## The owner's answers on the review (2026-12-06)

"as recommended"

- **R1, documented** (spec 9.5): a pointer stepped past its bank's end wraps within the bank, a pointer made from an
  integer too; on main the large model carried into the next bank. Within 9.3/9.5; to cross banks, rebuild the
  address from an integer.
- **R2, recorded:** an out-of-range index into a static array now wraps in 16 bits, as the small model's does; main's
  large model zero-extended it. Undefined in C; in the reviewer's main-against-branch comparison (large model, 7,500
  seeds) 145 generated programs changed output, every one to the small model's answer. Cross-compiler comparisons
  of the large model will show it.
- **R3:** the `E_DATA_BANK` clear in `ED_IndExpr` is kept, its comment says it is defensive.

## Not this unit

A file's code across banks (the next unit). Static data past 64 KB (see the owner's question, below).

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

## Not this unit

A file's code across banks (the next unit). Static data past 64 KB (see the owner's question, below).

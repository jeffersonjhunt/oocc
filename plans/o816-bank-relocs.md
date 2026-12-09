# .816: no relocations that can't change anything (oodos's ask, for 1.0)

Plan, 2026-12-08. oodos asks, through the owner: leave out `.816` relocations that can never change anything, by 1.0
if we can; optionally a `cl65 -t oodos` switch to bank-align a program's segments, off by default. They want to link
OOBASIC with oocc's ld65 at 1.0 instead of fixing mk816.py.

## The ask (oodos's words, summarised)

- src/ld65/o816.c tests every segment by moving it a page, even a bank-aligned one. OODOS always loads a
  bank-aligned segment at offset 0 of a bank, so a high-byte relocation (R_HIGH) against one always adds zero.
- 1, the fix: don't emit R_HIGH for a bank-aligned target. Keep R_BANK and R_LONG. The format and the loader don't
  change.
- 2, optional: a simple `cl65 -t oodos` switch to bank-align a program's segments, off by default. OODOS's shell has
  2,209 relocations, 899 of them R_HIGH, so about 40% would go.
- Why: relocations slow loading. OOBASIC (mk816.py) has 5,817, of which 4,782 do nothing.

## The facts

- **The loader's rule** (oodos 8ffe22c, docs/oodos2-programmers-guide/06-the-816-format.md, "Segments"): a
  segment's alignment is 8 (a page) or 16 (a bank's start), and "OODOS gives each segment its bytes in memory as
  whole pages, within one bank, at a page's start or a bank's as its alignment asks". So a bank-aligned segment's
  base is always a multiple of $10000: an address in it has the same low 16 bits wherever it is loaded, and only its
  bank byte moves. That is the premise of the ask, and it holds.
- **How o816.c finds relocations** (`O816WriteExpr`): every field is evaluated with every segment at base 0, then
  with one segment moved a page, a bank, and to the last page it may start on. A field that changes with one
  segment is relocated as the first kind that predicts it at the bases the loader may choose: a page up, the last
  page, a bank up, and both. A bank-aligned segment is tested at the page bases too, which it can never have; that
  is why a 16-bit address into one gets an R_HIGH.
- **The fix, in one place:** for a bank-aligned target, the bases are only those the loader can give it, a bank up
  (and two banks up, so a carry can't hide). Then:
  - a 16-bit address into it is constant: written as it is, no relocation (the R_HIGH goes);
  - its bank byte still changes: R_BANK, as today;
  - a 24-bit address still changes in its bank byte: R_LONG, as today (one record either way);
  - `PEA ^x * $100 + >x` (high byte and bank): R_LONG at the byte before, as today.
  A page-aligned segment is untouched, so a program without bank-aligned segments links to the same bytes.
- **Bank-aligned segments today:** a memory area whose first ld65 segment has `align = $10000`, or that is a whole
  bank (o816-layouts, merged). `cfg/oodos.cfg` has none, so `cl65 -t oodos` programs don't change. test/oodos uses
  them: prog1-o816.cfg (CODE, BUF), prog816-o816.cfg (CODE2, DATA) and DATABANK.816's config.
- **test/oodos/ld65.sh's mk816 parity check** compares ld65's relocations with mk816.py's for hello, keys, clk,
  spin, blkt and asm. mk816.py emits the R_HIGHs this drops, so where those programs have a bank-aligned segment the
  check must accept their absence (and nothing else).
- **The switch's cost** (oodos's own s7-loader.md, P14 and "Fragmentation"): each bank-aligned segment takes a bank
  start, so a program with five segments takes five bank starts. That is why it is off by default.
- **oodos is pinned** at oocc 225b0ca42 and moves once, at 1.0; this would be in 1.0 if it is built before R2.

## Questions for the owner

1. **Do the fix for 1.0.** **Recommended:** yes, as unit R0, before the release commit (R2). It is one change in
   `O816WriteExpr`'s bases for a bank-aligned target, plus the parity check's allowance.
2. **Its scope: what "can never change anything" covers.** **Recommended:** exactly the loader's rule: a
   bank-aligned target is tested only at bank bases, so every field into it that the loader can't change is written
   without a relocation. In practice that is the R_HIGHs oodos named; R_BANK and R_LONG stay. No other kind of
   relocation is dropped, and page-aligned segments are untouched.
3. **The switch.** **Recommended:** yes, for 1.0: `cl65 -t oodos --bank-align` links by a second config,
   `cfg/oodos-bank.cfg`, the same as oodos.cfg but with every memory area bank-aligned; off by default. The docs
   (doc/oodos.md, getting-started) say what it costs: a bank start per segment.
4. **The guard.** **Recommended:**
   - page-aligned programs: every `cl65 -t oodos` program and the libraries link to the same bytes as main;
   - bank-aligned ones: a check in test/oodos that links each test program at two bank bases (as the loader may
     place it) and confirms the loaded images agree once relocated by the new table: it fails if a needed
     relocation were dropped;
   - the parity check allows only the dropped R_HIGHs against bank-aligned targets, counted;
   - the OODOS runs (test/oodos's harness loads and runs the bank-aligned programs, DATABANK.816 and the split
     ones) pass, and one program is also built with `--bank-align` and run;
   - the relocation counts before and after for the test programs, reported (as a record, not a guard).
5. **This is an interface change** (the `.816` files oodos loads), so: plan reviewed now (this file, by you), then
   one adversarial review of the change. **Recommended:** as stated; oodos's loader and format don't change.

Say "as recommended", or answer by number. The answers are recorded below, verbatim, before any code.

## The owner's answers (2026-12-08)

"as recommended"
1. The fix goes in for 1.0, as unit R0, before the release commit (R2).
2. Its scope is the loader's rule: a bank-aligned target is tested only at bank bases, so every field into it that
   the loader can't change is written without a relocation (in practice the R_HIGHs). R_BANK and R_LONG stay;
   page-aligned segments are untouched.
3. `cl65 -t oodos --bank-align` links by cfg/oodos-bank.cfg (every memory area bank-aligned), off by default; the
   docs say it costs a bank start per segment.
4. The guard as listed: page-aligned programs and libraries identical to main; a two-bank-base check for the
   bank-aligned test programs; the parity check allows only the dropped R_HIGHs; the OODOS runs pass, one program
   built with --bank-align; the relocation counts reported as a record.
5. Plan reviewed by the owner; one adversarial review of the change.

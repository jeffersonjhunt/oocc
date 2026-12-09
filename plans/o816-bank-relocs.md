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

## Progress

**The commits** (branch `fix/o816-bank-relocs`, off `plan/release-1.0` 7212c9998):

1. `89e2067b1` ld65 o816 (`src/ld65/o816.c`): `BasesOf` gives the bases a segment is tried at. A bank-aligned one
   only a bank and two banks up (the second so that a carry can't hide), both to find whether a field moves with it
   and to find how; a page-aligned one keeps today's (a page, a bank and its last page to find; a page, its last
   page, a bank and both to fit). So a 16-bit address into a bank-aligned segment, and its high byte, are written as
   constants; R_BANK, R_LONG and the `PEA ^x * $100 + >x` case (one R_LONG at the byte before) are as before. The one
   extra: that PEA case at a segment's first byte, which has no byte before and so was an R_HIGH and an R_BANK, now
   drops the R_HIGH for a bank-aligned target. The header comment states the rule. The format doesn't change.
2. `a875cb9d2` `cl65 -t oodos --bank-align`: links by `cfg/oodos-bank.cfg`, oodos.cfg with `align = $10000` on each
   memory area's first segment (STARTUP, LIBCODE, CODE2-4, LIBCODE2, RODATA); off by default; refused without
   `-t oodos` or with `-C`. `make lib` copies it to `lib/oodos-bank.cfg`; install takes it from `cfg/` with the rest.
   cl65 --help lists it.
3. `9fb406866` the guard in `test/oodos/ld65.sh` (below), `test/oodos/banks.py`, `cmp816.py --bank-high` and
   `--rodata-code`, and the test map's rules for the two new paths (`cfg/oodos-bank.cfg`: oodos;
   `test/oodos/banks.py`: oodos-ld65).
4. `13d11379d` `test/oodos/run.sh`: BANKS.816, databank.c linked by `--bank-align`, every segment checked
   bank-aligned, run under OODOS and compared with the host's lines (23 runs).
5. `0641b8b0b`, `35ccd1187` the docs: cl65.sgml's option list and entry, doc/oodos.md's "Bank-aligned programs:
   --bank-align" (what it does, its cost: a bank's start per segment) and the rule in its Alignment and
   hand-written-assembly paragraphs, getting-started.md's paragraph and config lists.

**The guard's figures:**

- **Page-aligned programs, the same bytes as main** (origin/main 6c443de53, built from `git archive` in scratch):
  377 `.816` files linked by both trees from the same sources: every `cl65 -t oodos -O` program of test/oodos's
  (RUNNER, FIRST, SPLIT, the 11 lean ones, DATABANK.816 by oodos.cfg), KINDS, and the 354 of test/corpus/val and
  ref that build for OODOS. The 370 without a bank-aligned segment are byte for byte main's; the 7 that differ are
  exactly the bank-aligned ones (HELLO, KEYS, CLK, SPIN, BLKT, ASM, DATABANK.816's layout), each by its R_HIGHs into
  bank-aligned segments and nothing else (the counts below). The libraries: their objects are built by cc65, ca65
  and ar65, which this branch doesn't touch, and differ from the archive build's only in build metadata (the
  banner's `Git <sha>` against `N/A`, the include files' absolute paths, the times); what they link is the same in
  all 370.
- **Two placements** (`banks.py`, in ld65.sh): each `.816` loaded as the loader would (each relocation applied at
  its target's base) at a rising and a falling placement, page-aligned segments a page in and on their last page,
  against ld65's own plain link at the same addresses: 10 checks, all agree: HELLO, KEYS, CLK, SPIN, BLKT, ASM,
  kinds.s with every area bank-aligned (`kinds-bank`: 8 relocations, 15 as it is) and as it is, DATABANK.816's
  layout, and FIRST by `--bank-align`.
- **The deliberate break** (not committed): `AddReloc` made to drop R_BANK against a bank-aligned target, ld65 rebuilt.
  ld65.sh: 26 passed, 13 failed: the two-placement check failed for HELLO, KEYS, CLK, SPIN, BLKT, kinds-bank,
  databank and first-bank (both placements, e.g. HELLO 6 bytes differing from offset $0031, first-bank's CODE 196 and
  LIBCODE 34), and the mk816.py parity for the five prog1 programs. ASM and kinds (page-aligned) passed, as they
  should: ASM's bank bytes are of page-aligned segments. Restored from the commit, rebuilt: 39 passed.
- **mk816.py's parity** (cmp816.py `--bank-high`, field by field, where it was `cmp`): only mk816.py's R_HIGHs against
  a bank-aligned segment may be missing, and ld65 may write none: HELLO 38, KEYS 29, CLK 26, SPIN 1, BLKT 61, ASM 8
  left out; ASM's RODATA kind as before.
- **The OODOS runs** (`test/oodos/run.sh`): 23 runs, COM1 the host's, BANKS.816 included (5,627,112 cycles against
  DATABANK.816's 7,502,570, a record).

**Relocations before and after** (a record, not a check):

| Program | Before | After | R_HIGH dropped |
|---|---|---|---|
| HELLO.816 | 45 | 7 | 38 |
| KEYS.816 | 31 | 2 | 29 |
| CLK.816 | 33 | 7 | 26 |
| SPIN.816 | 2 | 1 | 1 |
| BLKT.816 | 80 | 19 | 61 |
| ASM.816 | 27 | 19 | 8 |
| DATABANK.816 (RODATA bank-aligned) | 593 | 463 | 130 |
| all page-aligned programs | | unchanged | 0 |

By `--bank-align`, against oodos.cfg: FIRST 1,506 to 814, RUNNER 699 to 305, DATABANK 593 to 253, SPLIT 6,915 to
6,577 (its code split's calls are long).

**The gate:** `=== oocc ci (changed: native oo2 oodos oodos-ld65 oodos-run oodos-suites) PASSED: 35ccd1187 on aarch64 (18:47:20)` (`flock ... sh ci/check.sh changed`, once, at the branch's last code commit; this Progress is content).

### The review (2026-12-08), for the owner's disposition

One round by a fresh read-only reviewer at 44ef23fba. The premise holds in the loader's code: oodos2/fs/ld.c asks
the kernel for a bank's start (KP_BANK, MF_BANK in kernel/mem.s) exactly when a segment's alignment byte is 16,
with no fallback, in every OODOS 2.x tag; ld65 writes that byte from the same value BasesOf reads.
- R0R-1 (major, real): a relative branch (`brl`, `per`) or an unmasked difference between two bank-aligned
  segments is written as a constant, silently wrong (`brl far2` from CODE to CODE2, both `align = $10000`: rc 0,
  bytes 82 fe ff, a BRL into its own instruction), where main refuses it ("it moves with the addresses of two
  segments"). Moving either segment by a bank changes the value only above the field's bits, and the mask hides
  that. Reproduced by the owner's session.
- R0R-2 (nit): doc/oodos.md's "`^sym >> 1` is one" holds only for page-aligned targets now; the two-bank test
  refuses it for a bank-aligned one.

The owner: "as recommended".
- R0R-1: fixed. Finding the segments a field moves with also compares the full (unmasked) value for a
  bank-aligned segment, used only for the two-segment refusal, so a branch or difference between two bank-aligned
  segments is refused as on main. A must-fail test links that case; the 377-program comparison is re-run. The
  reviewer checks the fix.
- R0R-2: fixed (doc/oodos.md's `^sym >> 1` sentence).
- The builder's questions: 1 the libraries compared through the programs that link them, accepted; 2 the six
  prog programs' mk816 parity compared field by field, accepted; 3 the first-byte PEA case drops its R_HIGH, kept
  (the review checked it); 4 cfg/oodos-bank.cfg's map rule selects oodos only, kept.

**After the review** (R0R-1, R0R-2; the owner: "as recommended"):

- `cf78a6ca0` the fix: finding the segments a field moves with also compares the whole value for a bank-aligned
  segment, counted only toward the two-segment refusal. A BRL, PER or unmasked difference between two bank-aligned
  segments is refused as on main ("it moves with the addresses of two segments"); alone, a value that a bank-aligned
  segment changes only above its field is still a constant. The header comment says so.
- `c41bd8912` the test (ld65.sh): brl.s and diff.s, between CODE and CODE2 both bank-aligned, must be refused with
  that message; loword.s (`.loword(far - start)`, `.loword(var + far)`) must link and agree at two placements
  (banks.py: 1 relocation, an R_HIGH against DATA). Against ld65 at 44ef23fba it fails 2 (both linked); now 42
  passed, 0 failed. The review's repro (t5) is refused, as main refuses it.
- `28f63e99d` doc/oodos.md: `^sym >> 1` passes unrelocated only for a page-aligned `sym`; for a bank-aligned one it
  is refused (checked).
- The 377 programs link the same as before the fix, so still: 370 byte for byte main's, the 7 bank-aligned ones
  differing only by their dropped R_HIGHs. banks.py: 11 checks, all agree.
- The gate, once: `=== oocc ci (changed: native oo2 oodos oodos-ld65 oodos-run oodos-suites) PASSED: 28f63e99d on
  aarch64 (19:07:06)`.

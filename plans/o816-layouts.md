# o816 layouts to retire mk816.py (oodos's ask 5), and ask 4's status — plan

This is the last of oodos's D2-switch asks in the owner's order (2026-12-07), after the warning (merged 7f67a0b7c).
Tier `undeployed`, class `behaviour`. One branch (`feat/o816-layouts`), both gates (x86-64 on the build host), and one
adversarial review.

oodos's words:
- "4. ld65 packing code across banks (file-to-bank by hand meanwhile)."
- "5. Later, to retire oodos's mk816.py: .816 output for one segment that is both code and data bank (prog1.cfg),
  and bank-aligning a data segment smaller than a bank."

## What mk816.py does, and what o816 lacks

- **What mk816.py does.** It is oodos's tools/mk816.py, unchanged at oodos 7dd27d8. It runs a link command again
  and again, with each segment moved a page and then a bank, and works out the relocations from what moved. Then
  it writes `.816`.
- **What it still builds today:**
  - the ca65 test programs: HELLO, KEYS, CLK, SPIN and BLKT with prog1.cfg, ASM with prog816.cfg, and TWO's
    `-databank`;
  - GWBASIC.816.
- **oodos's C already uses oocc's `o816`** (their DS3).
- **What o816 (src/ld65/o816.c) lacks for the ca65 programs:**
  1. **A memory area that is both code and data bank.** prog1.cfg's one `rw` area holds CODE, RODATA, DATA and
     BSS, with DBR = PBR. o816 takes the kind from the area's type, so it refuses the layout: "The entry ... isn't
     in a code segment's bytes".
  2. **Bank alignment for an area smaller than a bank.** o816 writes ALIGN_BANK only for an area of 256 pages. The
     loader already honours it for any size (oodos ld.c:173).
  3. **A BSS area of exactly a bank.** BLKT's BUF is one. o816's 9.3 pad (one byte after a `rw` area of whole
     pages, for C's one-past-the-end) turns 65,536 into 65,537, which is refused.
- **A silent hole found on the way:** a config `align = $1000` (or anything above a page and below a bank) on a
  segment is accepted, and the link address is aligned. But the `.816` says "a page", so the loader may not keep
  it. A source `.align $1000` is already refused with a clear message; the config form isn't.
- **A prototype exists (scratch only):** entry area as code, `align = $10000` as ALIGN_BANK, and no pad for a
  whole-bank area with no file bytes. With it, HELLO, KEYS, CLK, SPIN and BLKT came out **byte-identical** to
  mk816.py's output. ASM matched field by field, except one segment's kind (o816 writes code where mk816.py writes
  rodata; the loader treats the kinds alike).

## GW-BASIC

GWBASIC.816 needs more than this:
- a segment loaded in one place and run in another;
- two separate ld65 links joined by generated thunks;
- oodos's own answer 9(a) keeps GW-BASIC on the system's cc65 2.19.

oocc's ca65 also refuses one GW-BASIC idiom, `.define GXA () [GXP]` ("Expected a parameter name but found ')'").
- **2.19 accepted it.** oodos ran stock 2.19 (Debian 2.19-2), and it assembles. In 2.19's source, MacDef's loop is
  `while (CurTok.Tok == TOK_IDENT)`, so an empty list falls through to ConsumeRParen. Upstream later changed it to
  `while (Expect (TOK_IDENT, "Expected a parameter name"))`, which refuses one. This is an upstream regression, not
  oocc's.
- **The form can't be dropped.** `.define GXA (GXP)` would make GXP a parameter.
- **oodos's results with oocc 225b0ca42:**
  - the OODOS 2.x kernel (BOOT.BIN) is byte-identical to 2.19's;
  - with only this one-line scratch fix to MacDef, GWBASIC.COM, GWBASIC.OVL and GWBASIC.816 are byte-identical
    too. `.define X ()` is the only assembler difference they found.

## The change

1. **(a) The memory area that holds the entry is a code segment, whatever its type.** A program can then be one
   `rw` area with code and data and DBR = PBR, as prog1.cfg is. (The C side needs nothing; this is for ca65
   programs.)
2. **(b) A config `align = $10000`, or a source `.align $10000`, on an area's first segment** makes the `.816`
   segment ALIGN_BANK.
3. **Any segment `align` from $200 to $8000 is refused,** in the config and in the source alike, with the
   existing message. This closes the silent hole.
4. **The pad:** an area of exactly a bank with no file bytes (pure BSS) gets no 9.3 pad. Every other `rw` area
   keeps it.
5. **The cross-check** (test/oodos/ld65.sh) gains HELLO, KEYS, CLK, SPIN, BLKT and ASM.
   - Each is built with mk816.py from oodos's pinned tree and with an o816 layout of the same config.
   - They are compared with cmp816.py: byte-identical, except ASM's kind.
   - Also a `-databank`-style program whose data is bank-aligned, checked under the OODOS harness so that the
     loader places code and data in different banks. That gives back TWO's weakened check, which oodos noted.
6. **Docs:** doc/oodos.md (how to write these layouts) and spec 9.7 if it names o816's rules.

## Ask 4 (packing code across banks)

This is not what the code split did. The code split spreads **one** file over CODE..CODE4; oodos wants **many**
files placed in banks automatically. oodos lists it as "wanted, not needed". OOFS.BIN uses a hand table in its
Makefile, with ld65's overflow error as the guard, and their own answer 5 accepts that until oocc has packing.

The investigation's options:
- **P1:** ld65 places each object's section in the first bank with room. A few hundred lines, opt-in per segment.
  Safe for compiled C (every cross-module reference is 24-bit). Silently wrong for hand-written assembly that uses
  `JSR` across modules.
- **P2:** ld65 renames per object, plus a packing script.
- **P3:** nothing now.

## Questions for the owner

1. **What "retire mk816.py" covers.** **Recommended:** the ca65 programs (HELLO, KEYS, CLK, SPIN, BLKT, ASM and
   TWO), which this unit covers byte for byte. GW-BASIC stays on 2.19 and mk816.py, by oodos's own answer 9(a),
   until oodos asks otherwise. Load≠run and joined links are large ld65 changes with one user.
2. **How the code-and-data area is marked.** **Recommended:** (a1), the area holding the entry is code. No new
   syntax, and the prototype matched mk816.py with it. The alternative is an explicit marker in the config's
   FORMATS section: clearer, but new syntax.
3. **Ask 4.** **Recommended:** nothing now (P3), since oodos says "not needed" and has a working table. If they ask,
   P1 is its own unit, opt-in, for compiled C.
4. **ca65's `.define X ()`.** **Recommended:** accept it again in this unit, as 2.19 did (now confirmed), and
   record it in UPSTREAM-BUGS.md.
   - The fix is oodos's one line: skip the loop for a define-style list that starts with `)`.
   - The assembler is shared, so the 6502 targets get it too. It only accepts a source that was refused before, so
     every source that assembles today gives the same output.
   - The check: the empty form, `[GXP]` and `(GXP)` bodies, used as `lda GXA` and `lda GXA ,y`, with 2.19's
     bytes. A classic `.macro` with no parameters is unchanged.

## oodos's answers (their note, 2026-12-07, tested with oocc 225b0ca42)

- prog1's `align=bank` (HELLO, KEYS, CLK, SPIN): "from reading the code, a page should do, because the loader never
  lets a segment cross a bank". Not yet run that way. "We'll keep align=bank for now, so your byte comparison holds."
- GW-BASIC's two code segments: "likewise, they should only need to stay within one bank". Not yet run off a bank's
  start.
- Packing code across banks: "our hand table is fine for now".

Say "as recommended", or answer by number. The answers are recorded below, verbatim, before any code.

## The owner's answers (2026-12-07)

"as recommended"

1. "Retire mk816.py" covers the ca65 test programs: HELLO, KEYS, CLK, SPIN, BLKT, ASM and TWO's `-databank`.
   GW-BASIC stays on mk816.py (load≠run, two joined links) until oodos asks otherwise.
2. The memory area that holds the entry is a code segment, whatever its type (a1). No new syntax.
3. Ask 4: nothing now. oodos's hand table stays ("our hand table is fine for now").
4. ca65 accepts `.define X ()` again, as 2.19 did, with oodos's one-line MacDef fix. It is recorded in
   UPSTREAM-BUGS.md, and checked against 2.19's bytes.

## Progress

**The commits** (branch `feat/o816-layouts`):

1. `e7fcc280e` ld65 o816 (`src/ld65/o816.c`):
   - (a) the memory area holding the entry is a code segment, whatever its type;
   - (b) `align = $10000` in the config, or `.align $10000` in the source, on an area's first segment (offset 0 in
     the area) makes the `.816` segment ALIGN_BANK, as a whole-bank area already was;
   - the silent hole: each segment's config alignment (`SD->RunAlignment`) and source alignment
     (`SD->Seg->Alignment`) must divide a page or be a bank's at the area's start. Anything else is refused,
     `$200`-`$8000` (and a non-power of two above 1 that doesn't divide a page) with "the loader keeps a page's
     alignment at most, or a bank's at a memory area's start", a bank's on a later segment with "the loader keeps a
     bank's alignment only at a memory area's start". `align_load` needs nothing: ld65's config already drops it
     (with a warning) when load = run, and o816 refuses load ≠ run. A `$1000` on a later segment of a bank-aligned
     area would in fact be kept, but is refused too, as "The change" 3 says;
   - the 9.3 pad: not for an area of exactly 65,536 bytes with no file bytes;
   - `test/oodos/ld65.sh`: HELLO, KEYS, CLK, BLKT and ASM from the pinned oodos, by mk816.py from prog1.cfg and
     prog816.cfg (oodos's CMakeLists.txt arguments) and by ld65 from `test/oodos/prog1-o816.cfg` and
     `prog816-o816.cfg`, compared with `cmp`: identical, and ASM only at offset 64 (`cmp -l` exactly `65 1 2`). Then
     the alignments: bank-aligned by the config and by the source (the entry's byte 2 is 16), `$1000` from the
     config and from the source, `$200` and `$8000` from the config, and a bank's on DATA after RODATA, refused;
   - `test/oodos/run.sh`: DATABANK.816 (`test/oodos/databank.c`), linked by `lib/oodos.cfg` with
     `align = $10000` on RODATA (by sed, guarded), says from its own addresses whether its code and data are in
     different banks, its data at its bank's start and its variables in the data's bank; compared with the host's
     lines (21 runs now);
   - `doc/oodos.md`: "Layouts of your own: ld65's o816 format" (the kinds, a code-and-data area, the alignment
     rules, the size and the pad's exception). spec/ is unchanged: it doesn't state o816's rules (9.3 is C's rule,
     which the whole-bank BSS exception, for hand-written code, doesn't touch). doc/ca65.sgml says nothing of empty
     define lists, so it is unchanged too.
2. `de2ba0002` ca65 (`src/ca65/macro.c` MacDef): oodos's one-line fix, an empty define-style list accepted;
   UPSTREAM-BUGS.md's row; `test/oocc/asm/emptydef.s` in `test/oocc/run.sh`: `lda GXA`, `lda GXA ,y`,
   `lda GXB`, `lda GXB ,y`, `lda #ADD(1, 2)` (a `.define` with parameters), `lda #K` (one without a list) and a
   classic `.macro` must give `a7 10 b7 10 b2 10 b1 10 a9 03 a9 05 ea ea`. Main's ca65 gives the same bytes for
   the last three (checked by hand: the file without its GXA/GXB lines, `cmp` of the two links equal).

**Not done: SPIN.** The pin (`util/run816/oodos.pin`, 20d836ef3, which `ci/fetch-pin.sh` checks out) has no
`test/oo2/progs/spin.s`; it is younger. The pin's mk816.py also differs from 7dd27d8's (one more header check, the
reserved bytes), and so do hello.s and blkt.s. The prototype's SPIN match was with 7dd27d8. Moving the pin also
moves test/oo2/s1.sh's sources and test/oodos/osh.sh's `os.h` (its PENDING list), so it was left for the owner.

**Negative tests** (each guard seen to fail; "main" is the branch's base df0d6960c, built in a scratch export):

- `test/oodos/ld65.sh` with main's ld65: 13 passed, 11 failed:
  - HELLO, KEYS, CLK: "The entry, `M_PROG' + $0000, isn't in a code segment's bytes" (prog1's layout refused);
  - BLKT: "Memory area `M_BUF' holds 65537 bytes" (the pad);
  - ASM: `cmp -l` gave `51 10 20`, `65 1 2`, `83 10 20` (CODE2 and DATA written as a page);
  - `align $10000`: "segment 1's alignment is 8, not a bank's (16)"; `.align $10000`: refused ("aligned to
    $10000: the loader keeps a page's alignment at most");
  - `align $1000`, `$200`, `$8000` from the config: linked (the silent hole);
  - a bank's alignment after RODATA: refused, but by the old message.
- The source `.align $1000` refusal was already main's, so it was shown with a mutant: ld65 with the source
  alignment's `CheckAlign` line deleted gave 21 passed, 3 failed: `.align $1000` linked, `.align $10000` written as
  a page, and the bank's alignment after RODATA linked.
- `test/oodos/run.sh` with main's cl65/ld65: "FAIL: COM1 isn't the host's": `databank: the data NOT at its bank's
  start`. (Its "code and data in different banks" line held on main too: the loader put the page-aligned data in
  another bank anyway. The bank-start line is what tells.)
- `test/oocc/run.sh` with main's ca65: 71 passed, 1 failed, "asm/emptydef.s: ... emptydef.s:7: Error: Expected a
  parameter name but found ')'" (and line 8).

**Suites** (before the gates, at de2ba0002):

- `test/oodos/ld65.sh`: OODOS .816 by ld65: 24 passed, 0 failed
- `test/oocc/run.sh`: native 65816 tests: 72 passed, 0 failed
- `test/oodos/run.sh`: OODOS programs: 21 runs, COM1 the host's; SPLIT.816 4 code segments

**Gates** (at de2ba0002):

- arm64 (`ci/check.sh`, here): `=== oocc ci PASSED: de2ba0002 on aarch64 (22:11:24)`
- x86-64 (`ci/remote.sh <user>@<x86-64 host>`): `=== oocc ci PASSED: de2ba0002 on x86_64 (22:17:07)`

## The review and the owner's answer (2026-12-07)

Both gates passed at de2ba0002. The adversarial review of b2662ccdd found no high or medium bug. 72 existing OODOS
programs linked byte-identically with main's ld65 and the branch's. `.define X ()` matches a 2.19 ca65, built from
source, on 14 cases. The owner: "as recommended".

- **SPIN:** oocc's oodos pin (20d836ef3) predates spin.s. Moving the pin and adding SPIN is the next small unit.
- **The strict refusal is kept:** a $1000 alignment on a later segment of a bank-aligned area is refused, though the
  loader would keep it.
- **L1 (fix):** the whole-bank BSS exemption from the 9.3 pad also took C objects. A user cfg with 64 KB of C
  arrays in such an area linked silently, and the last one's end pointer wrapped. Main refused this. The fix: the
  exemption applies only when no C module (the compiler's model marker) has a segment in the area. Otherwise the
  area is refused as before. A negative test goes with it.
- **L2 (fix):** an alignment of a page or less is accepted without checking that the segment sits on it (`Rel %
  A`). Main had this too.
- **I1 (document):** a rw code-and-data area of whole pages gets the pad, one byte more than mk816.py writes.
  doc/oodos.md states the pad rule.
- **I2 (fix):** ld65.sh's refusal loop gains the non-divisor cases (`align = 3`, `.align 3`).
- **I3 (fix):** doc/oodos.md: bank alignment applies to a segment at its area's offset 0, and every other
  alignment is refused (e.g. $200-$8000, 3).

**After the review** (`2d11655de`, ld65 o816 and its tests and doc):

- **L1.** The whole-bank BSS exemption from the pad applies only when no C module has bytes in the area. `HoldsC`
  checks each section with bytes for an import of `__oocc_model_small` or `__oocc_model_large`.
  - cc65's native preamble (`n816_preamble`, codegen816.c) forces that import into every module, unconditionally.
  - Verified with od65 on four files in both models, with and without -O, and on `cl65 -t oodos -c`: a function
    with data, the review's two 32 KB arrays, a lone `int`, and an empty file. Every object carried it.
  - The library's assembly that imports the guard (setjmp.s, oscall.s) only makes the test stricter.
  - The size error now says "...and a data segment's last byte is kept free (but for a whole bank of assembly's
    BSS)".
- **L2.** `CheckAlign` refuses a segment whose offset in its area isn't a multiple of its alignment (`Rel % A`),
  with "...is aligned to $%lX, but starts $%lX bytes into memory area `%s', not on its alignment".
- **I2.** The refusal loop gains config `align = 3` and source `.align 3`.
- **New tests:**
  - L1: the review's repro, oodos.cfg plus `BIG`/`BIGBSS` (by sed, guarded), with `char a[32768]; char b[32768];`
    under `#pragma bss-name (push,"BIGBSS")` and a `main`. It must be refused with "Memory area `BIG' holds 65537
    bytes". BLKT still matches mk816.py byte for byte.
  - L2: RODATA of 3 bytes, then DATA with `.align $100`. It must be refused for its alignment.
- **I1, I3.** doc/oodos.md states:
  - the pad rule: every rw area of whole pages, an entry's code-and-data area included, one byte more than mk816.py;
    the one exception is a whole bank of assembly's BSS;
  - that bank alignment is for the segment at the area's offset 0, and every other alignment is refused.
- **Negative tests.** `test/oodos/ld65.sh` with the branch's ld65 before the fix (284914a93, a scratch export):
  26 passed, 2 failed.
  - "FAIL: DATA's .align $100 after 3 bytes of RODATA: linked" (L2)
  - "FAIL: a whole bank of C's BSS: linked" (L1)
  - The `3` cases pass there: 3 doesn't divide a page, so they were already refused.
- **Suites** (at 2d11655de):
  - "OODOS .816 by ld65: 28 passed, 0 failed"
  - "native 65816 tests: 72 passed, 0 failed"
  - "OODOS programs: 21 runs, COM1 the host's; SPLIT.816 4 code segments"
- **Gates:**
  - `=== oocc ci PASSED: 2d11655de on aarch64 (07:26:33)`
  - `=== oocc ci PASSED: 2d11655de on x86_64 (07:32:13)`

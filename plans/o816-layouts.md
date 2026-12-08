# o816 layouts to retire mk816.py (oodos's ask 5), and ask 4's status — plan

This is the last of oodos's D2-switch asks in the owner's order (2026-12-07), after the warning (merged 7f67a0b7c).
Tier `undeployed`, class `behaviour`. One branch (`feat/o816-layouts`), both gates (x86-64 on ren), and one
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

oocc's ca65 also refuses one GW-BASIC idiom, `.define GXA () [GXP]` ("Expected a parameter name but found ')'"). I
reproduced that with oocc's ca65. The investigation says 2.19 accepts it, which I couldn't confirm here (no 2.19 on
this machine). The likely cause is upstream cc65's macro-parser rework of 2025-07-04, not oocc.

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
4. **ca65's `.define X ()`.** **Recommended:** accept it again natively, in this unit, if 2.19 accepted it: an empty
   parameter list is a reasonable form, and refusing it is an upstream regression. Record it in UPSTREAM-BUGS.md.
   The fix is in ca65's macro parser; the builder confirms 2.19's behaviour from its source first, and comes back
   if it didn't accept it.

## For oodos (through the owner; their answers don't block this unit)

- Does prog1's `align=bank` (HELLO, KEYS, CLK, SPIN) need a bank's start, or would a page do? With (b), their
  config decides either way.
- Do GW-BASIC's two 255-page code segments need a bank's start, or only to stay within one bank?
- Ask 4: is the hand table fine for now?

Say "as recommended", or answer by number. The answers are recorded below, verbatim, before any code.

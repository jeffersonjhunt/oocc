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

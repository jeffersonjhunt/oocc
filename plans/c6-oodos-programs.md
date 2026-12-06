# C6: oocc programs under OODOS 2.x — the hosted C library — plan

**The source:** oodos's plan `hw/future/oocc-programs.md` (oodos origin/main 793b7cf), decided by the owner on
2026-12-06 and handed to oocc the same day. It is the authority for **what** is built: the system layer's mapping
onto OODOS functions, `fopen`'s modes onto `FSO_` flags, OODOS's errors onto `errno`, the console's line ends, the
heap's arenas, `argv` (`argv[0]` is `""`; spaces split, double quotes keep spaces and are removed, no escapes).
This file says **how** oocc builds it, and records oocc's own questions. OODOS's interfaces are frozen at 2.0: if
anything here needs an addition there, it stops and goes to the owner.

**Its place (the owner, 2026-12-06, "as recommended"):** after C4(e) (the large model's speed, in progress), before
the code-splitting unit. A stage of BRIEF's own, C6. The large data model it needs is C4's, merged.

## The card

The suites run on the **published OODOS 2.2 card** from S3, pinned by its sha256 (the owner: as recommended, 2.2
from the start rather than the 2.1 oodos's plan names; 2.2 adds only Tab in the shell):
`oo-2/oodos/2.2/oodos2-2.2.img.gz`, gzip sha256
`3de91a5466f1a61a31a741e6db248a927e1eaf14762f97ce70a413510c2ff63e`. Fetched and checked as ci/fetch-pin.sh fetches
the others, cached, never built. A later card is a change of its own. oodos updates its own plan's answer 3 (the
owner tells it).

## Branches (oodos's plan's order)

- **C6(a), `feat/c6a-oodos`:** parts 1-4 (crt0 for OODOS, the system layer `libsrc/native816/oodos/`, the heap over
  `MEM_ALLOC`, the link) and a first program run under OODOS on the card: files, the heap across banks, `argv`, time
  and exit codes, its output compared with gcc's.
- **C6(b):** part 5, `test/val` and `test/ref` as `.816` programs on the card; figures beside vbcc's.

## Questions for the owner

1. **How a program is built.** (Revised 2026-12-06 on the owner's point: no Python on OODOS or the OO-2, and oocc
   compiled by oocc is to run under OODOS, stage C5, so the tool chain can't depend on Python or a shell script.)
   - (a) **ld65 writes `.816` itself**, a new output format beside its `bin`, `o65` and `xex` (`src/ld65/o816.c`,
     chosen by the link config's `FORMAT`). ld65 already knows every relocation from its fixups, so it writes the
     table directly (high byte, bank byte, 24-bit address, ch. 6) in one link. **And `cl65 -t oodos`**, a cc65
     target: the large model, `lib/oodos.lib`, `oodos.cfg`, one command from source to `PROG.816`. Both are C, so
     they come along when oocc is built by oocc. oodos's `mk816.py` stays as a host-side check in oocc's gate only:
     the same program made both ways, and both files checked with `mk816.py --dump` (as the loader checks them);
     the card's own loader is the final check.
   - (b) A shell script driving oodos's `mk816.py` (the earlier recommendation): quickest now, but Python and the
     shell don't exist on OODOS, so it would be replaced before C5.

   **Recommended: (a).** A new ld65 format is upstream's own pattern (o65 is the model for it), and it's the only
   one of the two that survives self-hosting. It adds a part to C6(a): the format and the target, before crt0.
2. **Models.** OODOS never gives a program its data in bank 0, so **only the large model** is built for OODOS
   (`lib/oodos.lib` is large, and the model guard refuses a small object). **Recommended: large only.**
3. **How the suites run on the card.**
   - (a) A runner program, built by oocc, that runs each test by `PROC_RUN` from a list in one boot and prints each
     one's exit code; the test's own output goes to the console. The programs go on a volume made by oofs's
     `mkfs.oofs` and `oofs cp` (from the oofs pin), beside the card, as oodos's own `test_oo2_run` does. A harness
     in oocc (ooe-6502's test API, as `test/oo2/s1` is) boots the card, starts the runner, and splits the console's
     output by test.
   - (b) Each test typed at the shell, one at a time.

   **Recommended: (a).** `PROC_RUN` gives the exit code and how the program ended, one boot runs hundreds of
   programs, and it is the way oodos tests its own loader.
4. **The stack.** OODOS gives 4 KB unless the header asks (at most 16 KB, in bank 0's pool).
   - (a) 4 KB by default, as OODOS's; a program asks for more at link time (a linker symbol `mk816.py --stack`
     reads). The suites ask for what they need.
   - (b) 16 KB for every program.

   **Recommended: (a).** Bank 0's pool is shared by every running program; most need little.

## Not this stage

OODOS's own C moving to oocc (after D2, if oocc replaces vbcc); floating point (CF, waits for ooe-6502's OO-AP
model); the code-splitting unit (after C6).

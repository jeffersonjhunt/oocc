# oocc's roadmap: 1.5, 1.6, 2.0 and the future

The owner, 2026-12-11. This file replaces BRIEF.md's stage table as the order of the work after 1.0. The stages still
open there (C5, CF) are placed below. Drafted from main at c7229e7 (2026-12-10). A proposal until the owner merges
it.

## The decisions behind it (the owner, 2026-12-11)

1. **The memory models come first**, with the classic names (plans/models-1.5.md):
   - **TINY**: code and data in bank 0, near calls. By convention it is for OODOS's kernel and drivers only.
   - **SMALL**: near code in one bank, 16-bit data pointers into a data bank of the program's own.
   - **MEDIUM**: today's small model, unchanged. Far code, 16-bit data in bank 0.
   - **LARGE**: today's large model, unchanged. Far code, 24-bit data pointers, static data in one bank of at
     most 64 KB.
   - **HUGE**: LARGE with static data across banks, as Borland's huge model had it. It is for Objective-C, in 2.0.
   - Objects over 64 KB (Microsoft C's huge) are not a model. If they come, they come as a `huge` pointer
     qualifier (Future).
2. **The self-hosted compiler comes sooner.** The front-end work C5 step 3 needs moves into 1.5: frames over 255
   bytes, struct returns over 4 bytes, C99 declarations and non-constant initialisers. C5 step 3 follows 1.5
   directly.
3. **Objective-C is 2.0, on POC's translator with a runtime of oocc's own under zlib.** POC's objc1 is used as a
   host tool and is not distributed with oocc. objcrt and objpak (LGPL) are not used, ported or read. The runtime
   is written clean-room from a spec of the interface objc1's output calls (2.0, unit 3).

## 1.5: the memory models and the front end

Plan: plans/models-1.5.md. In order:

1. The models spec: ABI sections 2 and 9 become one models chapter; one `--model` option; a marker symbol and a
   library for each model.
2. The rename: today's small becomes MEDIUM, and `--model` replaces `--data-model`.
3. Frames over 255 bytes, in every model (ABI 6 and 9.4, "not yet built").
4. The front end: struct returns over 4 bytes, C99 declarations, non-constant initialisers.
5. A `far` data qualifier for the near-data models.
6. TINY.
7. SMALL, with its software stack.
8. Libraries and CI for every model.
9. C5 step 1 (plans/oocc-on-oo2.md): `malloc` and `free` in O(1) under OODOS, `stat`, `access`, `isatty`,
   `getpid`, `utime`, a `spawnvp` over `PROC_RUN`, a faster `getc`, and the `sizeof (*p)` bug.
10. C5 step 2: ca65 and ld65 as OODOS programs, test/asm passing on the emulated OO-2.
11. 1.0's accepted follow-ups: the dead `pha; pla` and the helper calls counted as reading r0-r3
    (plans/r0-loop.md F3, F4), and the unused-warning gap (plans/unused-warn.md M1). J4 goes with unit 3.

**Done when:** the corpus passes in every model; the OOFS trial passes in MEDIUM and LARGE; oodos's programs build
byte-identical to 1.0's apart from the rename; ca65 and ld65 run on the emulated OO-2. Then OODOS's D2 (vbcc or
oocc) is put to the owner again.

1.5 is large. If smaller steps are wanted, units 1-3 and 5-8 are 1.5, and unit 4 is 1.5.x (question 1 of
plans/models-1.5.md).

## 1.6 (or 1.5.x): the self-hosted compiler (C5 step 3)

- `fp.c` reduced to what oocc uses, and `codeent.c`'s one `long long` rewritten.
- cc65 built as an OODOS program, in LARGE, code split across banks (plans/code-split.md).
- Its corpus compiled on the 65816 and checked against the host's output; its speed and stack measured.
- That measurement, not the study's estimate, decides the C and assembly IDE (oocs phase 5).

## 2.0: Objective-C

1. **HUGE:** static data across banks, reached by `f:` addressing; each module's data in a bank of its own.
2. **objc1 on the host:** POC built on Linux (arm64 and x86-64), with an oocc back-end profile for its driver.
   Its output compiled by `cc65 --model huge`.
3. **The runtime** (working name `oort`, zlib):
   - first, a spec of what objc1's output calls, written from POC's documentation and from generated code: the
     lookup, the class, metaclass and method-list layouts, and the init tables;
   - then the runtime, built from that spec alone;
   - the lookup and the method cache in assembly, leaving `r0` for `__callr0`;
   - laid out for the 65816: constant metadata in a far bank, pointer hashes through `uintptr_t` (32 bits).
4. **Class tables by ld65's `CONDES`**, in place of POC's postlink. Needs a small cc65 hook (a pragma or attribute)
   so the generated C can mark a module's class-init routine as a constructor.
5. **A collections library of oocc's own** (zlib), in place of objpak.
6. **`.m` files in cl65.**
7. **Objective-C programs as `.816` programs on OODOS.**

**Done when:** the runtime's own test suite passes in run816, and an Objective-C program runs under OODOS on the
emulated OO-2.

## Future

- objc1 run on the OO-2, or an Objective-C front end of oocc's own (objc1 is LGPL: shipping it on the OO-2 ships
  an LGPL program).
- CF, floating point, when ooe-6502 models the OO-AP (APE1). It can land in any release.
- A `huge` pointer qualifier for objects over 64 KB.
- `long long`.
- The optimiser: ABI 9.5's cheaper forms (arithmetic and order on the low word), and no store to `r0` before
  each `[r0],y`.
- OOUI's Objective-C bindings.

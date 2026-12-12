# oocc's roadmap: 1.5, 1.6, 2.0 and the future

The owner, 2026-12-11. This file replaces BRIEF.md's stage table as the order of the work after 1.0. The stages still
open there (C5, CF) are placed below. Drafted from main at c7229e7 (2026-12-10). A proposal until the owner merges
it.

## The decisions behind it (the owner, 2026-12-11)

1. **The memory models come first**, with the classic names (plans/models-1.5.md). Only C needs a model: OODOS's
   kernel is assembly, and each instruction picks its own addressing. A model is two choices, code near (`JSR`,
   one bank) or far (`JSL`, many banks) and data near (16 bits, through DBR) or far (24 bits, through `[dp],y`),
   plus a `__far` pointer qualifier:
   - **MEDIUM**: today's small model, unchanged. Far code, 16-bit data in bank 0.
   - **LARGE**: today's large model, unchanged. Far code, 24-bit data pointers, static data in one bank of at
     most 64 KB. The default for `-t oodos`, and for OODOS's own C (OOFS.BIN).
   - **SMALL**: near code in one bank, 16-bit data pointers into a data bank of the program's own, with a
     software stack for what a pointer must reach. Built only if a measurement on real programs shows it beats
     LARGE (OODOS 2.8's shell commands, moved out into programs, are the first to measure).
   - **No TINY.** Its one intended user was a kernel in C, and there is none; bank 0 is OODOS's, for its
     processes' stacks and direct pages. If a C kernel ever comes, TINY is a link layout, not a model.
   - **No HUGE model.** Static data across banks is LARGE plus `__far` on objects, which Objective-C needs in 2.0.
   - Objects over 64 KB (Microsoft C's huge) are not a model either. If they come, they come as a `huge` pointer
     qualifier (Future).
   - `--model` comes in beside `--data-model`, which keeps working through 1.5, marked deprecated, and goes a
     release later, as OODOS's `/` switches did.
2. **The self-hosted compiler comes sooner.** The front-end work C5 step 3 needs moves into 1.5: frames over 255
   bytes, struct returns over 4 bytes, C99 declarations and non-constant initialisers. C5 step 3 follows 1.5
   directly.
3. **Objective-C is 2.0, with a front end and a runtime of oocc's own, both under zlib.** It is for an object
   toolkit for OODOS programs, and for OOUI's bindings. POC's objc1 (LGPL) is a prototype on the host only: it
   proves the runtime and measures what a message send costs on the 65816, and it is never distributed with oocc.
   An Objective-C front end inside cc65's parser replaces it before 2.0 ships, so the SDK stays self-contained and
   its licence clean. objcrt and objpak (LGPL) are not used, ported or read. The runtime is written clean-room from
   a spec of the interface objc1's output calls (2.0, unit 3).

## 1.5: the memory models and the front end

Plan: plans/models-1.5.md. In order:

1. The models spec: ABI sections 2 and 9 become one models chapter; one `--model` option; a marker symbol and a
   library for each model.
2. The rename: today's small becomes MEDIUM, and `--model` comes in, with `--data-model` kept and deprecated.
3. Frames over 255 bytes, in every model (ABI 6 and 9.4, "not yet built").
4. The front end: struct returns over 4 bytes, C99 declarations, non-constant initialisers.
5. The `__far` data qualifier for the near-data models.
6. SMALL, with its software stack, only if its measurement beats LARGE; otherwise it is dropped.
7. Libraries and CI for every model.
8. C5 step 1 (plans/oocc-on-oo2.md): `malloc` and `free` in O(1) under OODOS, `stat`, `access`, `isatty`,
   `getpid`, `utime`, a `spawnvp` over `PROC_RUN`, a faster `getc`, and the `sizeof (*p)` bug.
9. C5 step 2: ca65 and ld65 as OODOS programs, test/asm passing on the emulated OO-2.
10. 1.0's accepted follow-ups: the dead `pha; pla` and the helper calls counted as reading r0-r3
    (plans/r0-loop.md F3, F4), and the unused-warning gap (plans/unused-warn.md M1). J4 goes with unit 3.

**Done when:** the corpus passes in every model; the OOFS trial passes in MEDIUM and LARGE; oodos's programs build
byte-identical to 1.0's apart from the rename; ca65 and ld65 run on the emulated OO-2. Then OODOS's D2 (vbcc or
oocc) is put to the owner again.

1.5 is large. If smaller steps are wanted, units 1-3 and 5-7 are 1.5, and unit 4 is 1.5.x (question 1 of
plans/models-1.5.md).

## 1.6 (or 1.5.x): the self-hosted compiler (C5 step 3)

- `fp.c` reduced to what oocc uses, and `codeent.c`'s one `long long` rewritten.
- cc65 built as an OODOS program, in LARGE, code split across banks (plans/code-split.md).
- Its corpus compiled on the 65816 and checked against the host's output; its speed and stack measured.
- That measurement, not the study's estimate, decides the C and assembly IDE (oocs phase 5).

## 2.0: Objective-C

Before any of it: check that POC builds on today's Linux and macOS (arm64 and x86-64), and measure a message
send on the 65816 with objc1's output and a first runtime. That measurement is taken before the models' work
(1.5) is committed to.

1. **`__far` on objects:** static data across banks, reached by `f:` addressing; each module's data in a bank of
   its own. LARGE plus this is what a HUGE model would have been.
2. **objc1 on the host, as a prototype:** POC with an oocc back-end profile for its driver, its output compiled by
   `cc65 --model large`. It proves the runtime; it is not shipped.
3. **The runtime** (working name `oort`, zlib):
   - first, a spec of what objc1's output calls, written from POC's documentation and from generated code: the
     lookup, the class, metaclass and method-list layouts, and the init tables;
   - then the runtime, built from that spec alone;
   - the lookup and the method cache in assembly, leaving `r0` for `__callr0`;
   - laid out for the 65816: constant metadata in a far bank, pointer hashes through `uintptr_t` (32 bits).
4. **Class tables by ld65's `CONDES`**, in place of POC's postlink. Needs a small cc65 hook (a pragma or attribute)
   so the generated C can mark a module's class-init routine as a constructor.
5. **A collections library of oocc's own** (zlib), in place of objpak.
6. **An Objective-C front end of oocc's own**, inside cc65's parser, in place of objc1, before 2.0 ships.
7. **`.m` files in cl65.**
8. **Objective-C programs as `.816` programs on OODOS.**

**Done when:** the runtime's own test suite passes in run816, and an Objective-C program runs under OODOS on the
emulated OO-2.

## Future

- Objective-C compiled on the OO-2 itself, by oocc's own front end once the self-hosted compiler (1.6) runs there.
- CF, floating point, when ooe-6502 models the OO-AP (APE1). It can land in any release.
- A `huge` pointer qualifier for objects over 64 KB.
- `long long`.
- The optimiser: ABI 9.5's cheaper forms (arithmetic and order on the low word), and no store to `r0` before
  each `[r0],y`.
- OOUI's Objective-C bindings.

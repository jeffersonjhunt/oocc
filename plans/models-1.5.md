# 1.5: the memory models and the front end — plan

The owner, 2026-12-11: TINY for what small is used for now, restricted by convention to OODOS's kernel and what
else needs it; a SMALL of 16-bit code and data in a bank of its own; LARGE as it is; HUGE for Objective-C; the
classic names; and the front-end work for the self-hosted compiler moved into 1.5 (plans/roadmap.md). Drafted from
main at c7229e7. Nothing here is built; the questions at the end come first.

## Where things are (1.0, and main since)

- **Two data models** (spec/abi-65816.md): small (the default; 16-bit data pointers, all data in bank 0, DBR 0)
  and large (`--data-model large`; 24-bit pointers in 4 bytes, static data in one data bank of at most 65,535
  bytes, the heap anywhere, `size_t` 16 bits).
- **Code is always far:** `JSL`/`RTL`, function pointers 24 bits in 4 bytes, a file's code split across banks at
  `--code-bank-limit` (plans/code-split.md). `--memory-model` was removed after 1.0 (doc/release/next.md).
- **A program is one model:** each object imports `__oocc_model_small` or `__oocc_model_large`, which only that
  model's crt0 exports (spec 9.1). `-t oodos` is large only.
- **Frames:** a local more than 255 bytes from S is refused (spec 6, 9.4).
- **Structs and unions** by value only at 1, 2 or 4 bytes. C99 declarations and non-constant initialisers are
  refused where the self-host study found them (plans/oocc-on-oo2.md: 27 of cc65's 84 modules).

## The models

| Model | Code | Calls | Function pointer | Data pointer | Static data, heap | DBR | Stack, direct page |
|---|---|---|---|---|---|---|---|
| TINY | bank 0 | `JSR`/`RTS` | 2 bytes | 16 bits | bank 0 | 0 | bank 0 |
| SMALL | one bank, from 1 up | `JSR`/`RTS` | 2 bytes | 16 bits | the data bank, together at most 64 KB | the data bank | bank 0, plus a software stack in the data bank |
| MEDIUM | any banks from 1 up | `JSL`/`RTL` | 4 bytes | 16 bits | bank 0 | 0 | bank 0 |
| LARGE | any banks from 1 up | `JSL`/`RTL` | 4 bytes | 24 bits in 4 | statics: one data bank; heap: any bank | the data bank | bank 0 |

MEDIUM is today's small and LARGE today's large, byte for byte. HUGE (2.0) is LARGE with static data across
banks.

- **TINY.** OODOS owns bank 0 (oodos D3), so TINY is OODOS's own: its kernel, drivers and anything else in bank 0.
  User programs never use it. With the `far` qualifier (unit 5) the kernel reaches a program's buffers in other
  banks. Interrupt handlers are entered as spec 8 says; the stub's `JSL` becomes a `JSR`.
- **SMALL.** A program's code fits in one bank: no code split. The 16-bit pointers are resolved through DBR, so
  everything a pointer can reach is in the data bank: statics, the heap, and anything whose address is taken. The
  hardware stack must be in bank 0, so **every object whose address can escape lives on a software stack in the
  data bank**: address-taken locals and arguments, `va_list`'s arguments, struct temporaries (plans/rvalue-addr.md).
  Locals whose address is never taken stay on the hardware stack at `n,s`. This is spec 12's rejected alternative
  to decision 1, now with a model to justify it.
- **What each costs, to be measured in unit 7:** SMALL saves a byte and two cycles a call (`JSR`/`RTS`), and pays
  for its software stack in functions that take an address. PDCLib's stream drivers overflow a bank with `-O` in
  LARGE (plans/code-split.md), so a SMALL program using `printf` may not fit: to be measured, and a reason for a
  smaller `printf` in SMALL.

## The `far` qualifier

For the near-data models (TINY, SMALL, MEDIUM): a `far` pointer is LARGE's data pointer, 24 bits in 4 bytes, with
spec 9.4 and 9.5's rules for dereference, arithmetic, comparison and conversion. In LARGE it changes nothing.

- `char far *p`: a pointer to `far` data. Converting a near pointer to far gives its bank: 0 in TINY and MEDIUM,
  the data bank in SMALL (the data bank's number, from the link, never read from DBR). Converting far to near is
  an error unless cast, and the cast warns.
- Library: `_fmemcpy`, `_fmemset`, `_fmemmove`, `_fstrlen` and the like, as Turbo C had them, from LARGE's
  library routines (which already take 24 bits).
- Not in 1.5: `far` on objects (placing a static in another bank) and on functions. HUGE in 2.0 needs the first.

## The units

Each is one branch, one gate, one review, as plans/testing-in-proportion.md says.

1. **The spec.** spec/abi-65816.md sections 2 and 9 rewritten as one models chapter; the `far` qualifier; the
   software stack's convention for SMALL (where its pointer lives: a reserved direct-page word, `$20` or above,
   spec 5). Agreed by the owner before any code.
2. **The rename.** `--model tiny|small|medium|large`; `--data-model` removed (question 3); the default MEDIUM
   (question 4). Marker symbols `__oocc_model_<model>`. Libraries `oocc-<model>.lib`, `oocc-free-<model>.lib`.
   Shown by `ci/identity.sh`: MEDIUM and LARGE output identical to 1.0's apart from names.
3. **Frames over 255 bytes**, in MEDIUM and LARGE (spec 6, 9.4): an operand's address made by `TSC; CLC; ADC #n`
   into `r0`, reached by `(r0),y` (MEDIUM) or `[r0],y` with `r0+2` = 0 (LARGE). Ends J4 (plans/rvalue-addr.md).
   Unblocks 19 of cc65's modules.
4. **The front end.**
   - Struct returns of any size: the caller makes the space and passes its address hidden (question 5).
   - Structs and unions passed by value of any size, as spec 3 says ("copied into the argument area, padded to an
     even size").
   - C99 declarations, as far as cc65's own source needs them.
   - Non-constant initialisers for automatic aggregates.
   - Checked against the self-host study's 27 modules: each that failed on these builds.
5. **The `far` qualifier**, in MEDIUM first, then TINY and SMALL as they land.
6. **TINY**: the code generator's near calls and returns, 2-byte function pointers, `__callr0` near, the runtime
   helpers near; `cfg/tiny.cfg`; the corpus in run816 with code in bank 0.
7. **SMALL**: near code as TINY, plus the data bank and the software stack; the analysis of which objects go on it;
   `va_list` over it; crt0 setting DBR and the software stack's pointer.
8. **Libraries and CI**: every library in every model it serves (OOCLib in SMALL, MEDIUM and LARGE; the
   freestanding library in all four); `ci/test-map.txt` choosing a model's runs by what changed.
9. **C5 step 1**: OODOS `malloc` and `free` in O(1) by size classes (from util/selfhost/shim); `stat`, `access`,
   `isatty`, `getpid`, `utime`; `spawnvp` over `PROC_RUN`; a faster `getc`; the `sizeof (*p)` bug.
10. **C5 step 2**: `util/selfhost/port.patch` made properly in `src/` (16-bit-safe hashes, C89 or 1.5's C99), ca65
    and ld65 built as OODOS programs and passing test/asm on the emulated OO-2 under test/oodos's harness.
11. **1.0's follow-ups**: plans/r0-loop.md F3 and F4, plans/unused-warn.md M1.

Units 3 and 4 can start at once beside unit 1: they are the same in every model. Units 6 and 7 wait for 1 and 2.

## Tests

- The corpus (`test/corpus/val`, `ref`, `misc`) in every model, with and without `-O`.
- The differential test at its full seed count in every model the change touches.
- New: frames at 254, 255, 256 and 1,000 bytes, in every model; struct returns of 1 to 9 and 64 bytes, through
  `?:`, through a pointer call, from a variadic function; `far` pointers across banks in MEDIUM, TINY and SMALL
  (as test/oocc/large/farptr.c does for LARGE); in SMALL, an address-taken local in a recursive function, and
  `va_arg` of an address-taken argument.
- The mix of models still fails to link (spec 9.1), for every pair.
- The OOFS trial in MEDIUM and LARGE; oodos's OOFS.BIN, ECHO.816 and CTEST.816 byte-identical to 1.0's.

## Risks

- **CI time.** Four models doubles the model runs. plans/testing-in-proportion.md's rules hold; the full check
  belongs to the release.
- **SMALL's software stack** is the one new idea here. If its measurement shows MEDIUM is as good for OODOS's
  programs, SMALL can stay out (question 2).
- **The front end** is cc65's, shared by every model; struct returns touch the calling convention (spec 3, 4).

## Questions for the owner

1. **One release or two?** Recommended: one 1.5, as planned. If smaller steps are wanted, unit 4 is 1.5.x.
2. **Four models or three?** TINY is needed only when OODOS's kernel is compiled by oocc; SMALL only if its
   measurement beats MEDIUM for real programs. Recommended: all four in the spec now; build SMALL after TINY, and
   drop it if unit 7's measurement says MEDIUM is as good.
3. **`--data-model`:** remove it with no alias, as the clean-up after 1.0 removed options? Recommended: remove it.
4. **The default model:** MEDIUM (what `cc65` does today with no option), or LARGE (what `-t oodos` uses)?
   Recommended: MEDIUM for no target, LARGE for `-t oodos`, as now.
5. **Struct returns:** the hidden address as the first argument (in A; A and X in LARGE), moving the real first
   argument to the stack, or pushed last? Recommended: the hidden address in A (A and X), the real arguments all
   on the stack; the callee returns the address in A (A and X).
6. **The qualifier's spelling:** `far`, `__far`, or both? Recommended: `__far`, with `far` as a macro in a header,
   so it doesn't take a name from user code.
7. **TINY and far code:** may a TINY function call a far function (by `JSL`), declared `__far`? Recommended: not in
   1.5; the kernel calls out through its own assembly.

## Review, 2026-12-11 (the coordinator, after talking it through with the owner)

A proposal for the owner to confirm; nothing above is changed by it yet.

**Only C needs a model.** OODOS's kernel is assembly: oocc's assembler builds it, and each instruction picks its own
addressing (direct page, DBR-relative or long). The one piece of OODOS in C, OOFS.BIN, is LARGE and must stay so
until a measurement says otherwise (oodos hw/future/d2-switch.md: bank 0's pool can't hold its data, every call
crosses banks, and the structs it shares with the kernel change size with 16-bit pointers).

**Why bank 0 rules it.** D (the direct page) and S (the stack) are 16 bits: both can move anywhere, but only within
bank 0. OODOS gives every program its own direct page and stack from bank 0's pool (63,488 bytes, shared by up to 64
processes), so bank 0 is OODOS's scarcest memory. A near-data model whose data is in bank 0 (today's small, MEDIUM
here) doesn't suit OODOS programs; a near-data model whose data is in a bank of its own (SMALL) can't point at the
stack, hence its software stack.

**Proposed instead of the five models above:**

1. Describe the models as two choices: code near (`JSR`, one bank) or far (`JSL`, many banks), and data near
   (16 bits, through DBR) or far (24 bits, through `[dp],y`); plus the `__far` pointer qualifier, and later `__far`
   on objects.
2. **TINY is dropped.** It had one intended user, a kernel in C, and there is none. If one ever comes, TINY is a
   link layout of near code and near data in bank 0, not a compiler model of its own.
3. **LARGE stays the default for `-t oodos`**, and MEDIUM keeps its name for what `cc65` does with no target.
4. **SMALL is built only if it pays:** measured first on real programs (the shell commands that OODOS 2.8 moves out
   into programs are the natural first users), and dropped if LARGE is as good.
5. **HUGE is not a model:** it is LARGE plus `__far` on objects (statics placed in other banks), which 2.0's
   Objective-C needs.
6. **`--data-model` keeps working through 1.5** beside `--model`, marked deprecated, and goes a release later (the
   pattern the owner set for OODOS's `/` switches), instead of being removed with no alias.

**On the roadmap (plans/roadmap.md), agreed with the owner:**

- objc1 (LGPL) is used only as a prototype on the host, to prove the runtime and measure a message send on the
  65816; an Objective-C front end of oocc's own, inside cc65's parser, is planned before 2.0 ships, so the SDK
  stays self-contained and its licence clean.
- Whether POC builds on today's Linux and macOS (arm64 and x86-64) is checked first.
- The roadmap says what Objective-C is for (an object toolkit for OODOS programs, OOUI's bindings) up front.
- A message send's cost is measured before the models' work is committed to.

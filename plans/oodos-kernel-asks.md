# oodos's asks 1 and 2: a freestanding large-model library, and `<oodos.h>` beside `os.h` — plan

The owner, 2026-12-07: "bring oodos 1 and 2 forward". These are the first two of oodos's asks in its D2-switch plan
(oodos `hw/future/d2-switch.md` section 8, at oodos fb60b5c). OODOS 2.x's kernel C (`OOFS.BIN`: fs.c, cpm.c, ld.c
and liboofs) moves from vbcc to oocc's large model. This unit comes before the r0 pointer stage. Tier `undeployed`,
class `interface`, because oodos builds against both pieces. One branch (`feat/oodos-kernel-asks`), both gates, and
one adversarial review.

## The asks, as oodos states them

1. **A freestanding large-model start for an image with no `crt0`.**
   - `OOFS.BIN` is entered by the kernel, not by a program's start. It needs `string.h`'s functions and the runtime
     helpers, and no system layer, no heap and no `crt0`.
   - It also needs a sanctioned way to satisfy `__oocc_model_large`.
   - Today: linking `oo2-large.lib` with a header that exports the mark itself works, and pulls in only `strcpy`,
     `strlen`, `rt816`, `memcpy`, `memmove`, `memset` and `memcmp`. But it leans on the library's insides.
   - oodos also asks for a stated guarantee, with a test that holds it: those routines never assume DBR 0, a fixed D
     or a `crt0` variable, and `memcpy`'s stack stub is safe in an interrupt.
   - oodos wants this before its stage DS2.
2. **`<oodos.h>` and oodos's `os.h` together.**
   - Both define 68 of the same macros, and every one of the 68 is spelled differently. The values are the same.
     62 are function numbers and the like, where oocc writes `0x0001` and `os.h` writes `0x0001u`. Six (`FSS_*`,
     `PW_*`) are plain `0`, `1` and `2` in oocc against `0x000Nu` in `os.h`. Measured on oocc main and oodos
     fb60b5c's `os.h`.
   - So a program that includes both fails to compile ("Macro redefinition is not identical").
   - `os.h` is frozen as a source API, so the fix is oocc's.
   - oocc's other names (`oodos_call`, `oodos_callp`, `oodos_a`, `oodos_x`, `struct oodos_mem_*`) don't clash with
     `os.h`.

## The work

1. **A freestanding large-model library** (question 1 picks its form, question 2 its contents).
   - Large model only, with no `crt0` and no system layer.
   - It holds a module that exports `__oocc_model_large`, so linking the library satisfies the mark the compiler
     forces.
   - Built by `make -C libsrc native816` with the others, into `lib/`.
   - oodos links it with its own config (`oofs.cfg`) and entry (`head.s`). oocc ships no config for it.
2. **The guarantee, in spec 9.7** (a new paragraph, "The freestanding library"). Every routine in it:
   - reaches its data only through its arguments, the stack and the direct page as D points;
   - assumes neither DBR = 0 nor any particular D;
   - reads no `crt0` variable;
   - for `memcpy`, `memmove` and `memset`, is safe to call from an interrupt handler that interrupted another call
     to them.

   The caller's duty is stated too: DBR is the data bank of the C that calls it (9.7, 9.8).
3. **`<oodos.h>`'s 68 shared macros spelled as `os.h` spells them**, token for token (`0x0001u`), so including both,
   in either order, is clean. The other macros in `<oodos.h>` follow the same style.
4. **Docs:**
   - doc/oodos.md: the freestanding library (what's in it, how to link it, the guarantee) and `<oodos.h>` beside
     `os.h`;
   - spec 9.7.

## Tests

- **Freestanding, under run816:** a test image with no `crt0`, linked against the new library only.
  - Its own entry sets D to a page other than oocc's usual and DBR to a data bank that isn't bank 0.
  - It calls every routine in the library, with source and destination in different banks, including copies ending
    at a bank's last byte that 9.3 allows, overlapping `memmove` both ways, and `memcmp`/`strcmp` signs.
  - It checks the results.
  - It is seen to fail against a library routine that reads bank 0 by a 16-bit absolute address, and against one that
    assumes D = 0.
- **The link check:** the library's imports are all met within itself, plus the model mark. A module that imports a
  `crt0` or system-layer symbol fails the check, and that is shown once.
- **Interrupt safety** (question 3): a `memcpy` interrupted by a handler that itself calls `memcpy`, `memmove` and
  `memset`, with both results checked.
- **`<oodos.h>` with `os.h`:** a program including both, in both orders, compiles under `-W error`, and its function
  numbers are checked equal.
  - `os.h` is taken from the pinned oodos (`util/run816/oodos.pin`, fetched by `ci/fetch-pin.sh`), so a later
    difference between the two shows in the gate.
  - Shown failing against today's `<oodos.h>` ("Macro redefinition is not identical").
- **No change elsewhere:** `oodos.lib`'s and every other library's object code, apart from the new library, is
  unchanged. The C6 suites still pass under OODOS.

## Not this unit

oodos's asks 3–5:
- a lean start for programs that use only `os.h`;
- ld65 packing code across banks;
- the `o816` layouts to retire `mk816.py`.

The order the owner set (2026-12-07) is this unit, then the r0 pointer stage, then those.

## Questions for the owner

1. **The form of the freestanding piece.**
   - (a) **A library of its own,** `lib/native816-free-large.lib`. It holds `string.h`'s functions, the runtime
     helpers, `mem*` and a module exporting the model mark, and nothing else. A kernel that calls `printf` or
     `malloc` by mistake then fails to link, instead of quietly pulling in the system layer.
   - (b) **Only an object exporting the mark** (`lib/model-large.o`), used with `oo2-large.lib` as oodos does now.
     This is smaller to build, but the set of routines is whatever that library happens to hold, so it still leans
     on its insides.

   **Recommended: (a).** It is what oodos calls "sanctioned", and the guarantee then covers a fixed, named set.
2. **What goes in it.**
   - **Recommended:** `string.h`'s functions (all of them, not just the seven oodos uses now), the runtime helpers
     (`rt816`), and `memcpy`/`memmove`/`memset`'s stub.
   - Nothing from `stdlib`, `stdio` or `ctype` until oodos asks. Adding a pure function later is cheap; taking one
     away once oodos uses it isn't.
3. **The interrupt test.**
   - run816 can't raise an interrupt today: its ROM traps every IRQ and NMI as an error.
   - **Recommended:** add an option to run816 that raises an IRQ after a given number of cycles, through a vector the
     image provides, and test `memcpy` interrupted by a handler that calls `mem*` itself.
   - This is oocc's own emulator front end (util/run816), so it's ours to change.
   - The alternative is to leave the property argued from the code (the stub is built afresh on the stack for each
     call) with no test. oodos asked for a test.
4. **`<oodos.h>`'s fix.**
   - (a) **Spell the 68 as `os.h` does.** This works whichever header comes first and whether or not `os.h` is
     there.
   - (b) **Leave them to `os.h` when it is included** (`#ifndef OODOS2_OS_H`). This depends on the order: `os.h`
     after `<oodos.h>` would still clash.

   **Recommended: (a).**

Say "as recommended", or answer by number. The answers are recorded below, verbatim, before any code.

## The owner's answers (2026-12-07)

"as recommended"

1. (a): a library of its own, `lib/native816-free-large.lib`.
2. `string.h`'s functions (all of them), the runtime helpers and the `mem*` stub; nothing from `stdlib`, `stdio` or
   `ctype` until oodos asks.
3. run816 gains an option that raises an IRQ after a given number of cycles; `memcpy` interrupted by a handler that
   calls `mem*` is tested.
4. (a): `<oodos.h>`'s 68 shared macros spelled as `os.h` spells them, checked against the pinned oodos's `os.h`.

## The owner's answers on the builder's findings (2026-12-07)

The builder stopped before building the library, on two findings, and the owner answered "as recommended".

**Answer 2's premise was false.** "`string.h`'s functions (all of them)" assumed every one is freestanding. They
are not. Measured on the large model's objects (`od65 --dump-imports`, libwrk/native816-large):

- Twenty of C's 22 `string.h` functions import only the model mark, or another of the twenty: `memchr`, `memcmp`,
  `memcpy`, `memmove`, `memset`, `strcat`, `strchr`, `strcmp`, `strcoll` (`strcmp`), `strcpy`, `strcspn`, `strlen`,
  `strncat`, `strncmp`, `strncpy`, `strpbrk`, `strrchr`, `strspn`, `strstr`, `strxfrm` (`strlen`). (The builder's
  first report said 22; it is these 20.) `rt816.o` imports nothing.
- `strerror` imports `_PDCLIB_lc_messages`, from `_PDCLIB_stdinit.o`: PDCLib's locale tables and `stdin`,
  `stdout` and `stderr` (2,739 bytes of RODATA, 1,931 of DATA, 768 of BSS).
- `strtok` imports `_PDCLIB_strtok`, which reaches `_PDCLIB_constraint_handler`, then `abort_handler_s`, then
  `fprintf`, `_PDCLIB_serr` and `abort` (`raise`, `exit`): stdio and the system layer. It also keeps static state
  (`tmp` in DATA, `max` in BSS).
- The Annex K `_s` functions (`memcpy_s`, `memmove_s`, `memset_s`, `strcpy_s`, `strncpy_s`, `strcat_s`,
  `strncat_s`, `strerror_s`, `strerrorlen_s`, `strtok_s`) reach the constraint handler, or `strerror`, the same
  way.
- cc65's extras, one module (`cc65/string.o`: `strdup`, `strndup`, `stricmp`, `strcasecmp`, `strnicmp`,
  `strncasecmp`, `strcasestr`, `strnlen`, `stpcpy`, `bzero`, `__bzero`), import `malloc` and `toupper`.

1. **The library holds the twenty, `rt816`, the `mem*` stub and the mark module** (the builder's option (a)). It
   leaves out `strtok`, `strerror`, the `_s` functions and cc65's extras until oodos asks; doc/oodos.md names them
   and why. The link check holds the set. A program that calls one of them fails to link, rather than quietly
   pulling in the system layer, and that is shown once.
2. **The `os.h` check: the 62 the pin has.** The pinned oodos (`util/run816/oodos.pin`, 20d836ef3, 2026-12-05)
   predates S12f: its `os.h` lacks `MEM_ALLOC`, `MEM_FREE`, `MEM_INFO`, `MAF_CROSS`, `MAF_BANK` and `MAF_INBANK`,
   and its other 62 shared macros are spelled as fb60b5c's. The gate checks those 62 against the pin. The six are
   spelled as fb60b5c's `os.h` spells them. The pin isn't moved here: moving it is a change of its own, later, after
   which the test covers all 68.
3. **`strnlen_s`** is declared in `string.h` (under `__STDC_WANT_LIB_EXT1__`) and defined nowhere. PDCLib itself
   lacks it: its `functions/string` at 38b588d (oocc's import) and at its master today has no `strnlen_s.c`. It is
   recorded in UPSTREAM-BUGS.md, and not fixed in this unit.

## The owner's answers on the review (2026-12-07)

"as recommended"

- **F2 (major): the free test missed scratch reached through DBR.** A memcpy whose r0 was `a:r0` throughout passed
  81 of 81, plain and -O: its stray accesses land at $03:00xx, which nothing guarded. Fixed: entry.s fills the data
  bank's bytes below RODATA's start with a guard and checks them beside page 0's, and presets the direct page's 64
  bytes, requiring that the calls wrote it. Shown catching the reviewer's memcpy, plain and -O, and the same mistake
  in a scratch copy of one str* routine or rt816.
- **F1: link.sh checked imports, not segments,** though 9.7 credits it with "no static data". Fixed: a member with
  bytes in a segment other than LIBCODE fails, and the members examined are counted. Shown failing once on a member
  with a static variable.
- **F3: the free library didn't depend on the Makefile.** Fixed: `$(LIBF)` depends on it, and ar65 takes only the
  objects.
- **F6: run.sh asserted only exit 0.** Fixed: the output must also report its checks passed (a count above 0) and
  interrupts above 0, so a failure code that wraps past 255 can't read as a pass.
- **F4: doc/oodos.md's entry duties** gain the CPU state at the call (spec section 1), the stack in bank 0 and
  executable (the stub runs there), and the mark from the library (a head.s exporting it too is redundant).
- **F5: run.sh's comment** gives the interrupt period's margin.
- **F7: no change.** The six memory macros are documented as pending until the pin moves.

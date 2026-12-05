# C2: the `oo2` target and the OOFS trial — plan

BRIEF.md's stage C2: "the `oo2` target: crt0, runtime, a first libc, the ld65 config; the OOFS trial". **Done
when** (BRIEF): OOFS's trial, built by oocc, runs on the emulated OO-2 and is byte-identical to the host's (its
COM1 lines and its RAM volume), and its sizes and cycles are measured against vbcc's. Then OODOS's D2 is reopened:
the owner chooses whether oocc replaces vbcc.

Tier `undeployed`, class `behaviour`: one gate on arm64 and x86-64, one review round. The 6502 output unchanged.

## What was found before planning (2026-12-05, at oocc main 141df86b0)

- **The trial** is oodos's `test/s1` (merged in oodos main, 20d836e): `smoke.c`, `trial.c`, `print.c`, `s1.h` and
  `main816.c` over liboofs (oofs main 78042e5), each compiler with its own `crt0.s`, link script and Makefile. Its
  harness, `test/s1/run816.cpp`, boots a kit to the ROM monitor's prompt, writes the image at `$010000`, types
  `10000 C` (the monitor calls it by `JSL`), stops at each `s1_mark` for the cycles, and compares COM1's trial
  lines with the host's and the RAM device (banks `$10`-`$1F`, 1 MiB) with the host's image. It was written for kit
  oo2/0.5.
- **vbcc's yardstick** (BRIEF, kit 0.5): liboofs 123,749 bytes of code and 11,183 of constants, no data; mkfs
  2,987,480 cycles; a 4 KB insert 5,431,967 (median of 120); a lookup 184,967; the stack 581 bytes. vbcc's image
  `oodos-s1-vbcc:dev` is on this machine, so it can be measured again on the same kit.
- **ooe-6502** main is 5a43ce7: kit oo2/0.8 and the test API 0.11.0. run816 is pinned at 76a750d (kit 0.7's merge,
  API 0.10.0); the one API change since adds an IRQ call (6829c8f), nothing run816 uses.
- **The ABI already plans for this** (`spec/abi-65816.md` section 2): every C object in bank 0 with DBR 0; crt0
  copies `DATA` and `RODATA` there from the image; "C2's trial does (about 14 KB)"; data outside bank 0 (the RAM disk
  at `$100000`) is reached by an assembly helper with long addressing. `main816.c` reaches the RAM disk through
  far pointers, vbcc's 24-bit ones, so oocc needs its own `main816.c` with that helper.
- **OODOS 2.x now runs programs** (stages S4-S8): `.816` files placed by its loader, `OS_CALL` at `$00F800`, the
  wrappers of `os.h`. Its loader puts each segment in whatever bank it chooses and **the data bank is the data
  segment's**, while the stack and direct page come from bank 0's pool. An oocc program needs its data in bank 0
  (its 16-bit pointers reach the stack's objects through DBR 0), and the `.816` format has no way to ask for that.
  So oocc programs under OODOS need either an OODOS change or C4's far data (question 1).

## The design

**`lib/oo2.lib` and `lib/oo2.cfg`**, beside `native816`'s:
- the same compiled C library (PDCLib, cc65's extensions, the runtime), with a crt0 and a system layer of the OO-2's:
- **crt0** for an image the ROM monitor calls by `JSL` (as S1's): native 16-bit registers, a direct page and a
  stack in bank 0, `DATA` and `RODATA` copied into bank 0 and `BSS` cleared, DBR 0; `main`'s result back to the
  monitor in A, with its stack, D, DBR and P as they were.
- **the system layer**: stdout and stderr to COM1 by the ROM's `BIOS_PUTC` (`$FF0008`); stdin from COM1 by the
  ROM's input call; no files (`fopen` fails with `ENOSYS`); the time from the ROM if it offers one, else -1.
- **`oo2.cfg`**: the image at `$010000`, its head fixed as S1's (`JML start`, then the `RTL` marker at `$010004`);
  code in banks 1-3 by ld65's bank-sized memory areas; data, constants and BSS at their bank 0 addresses, loaded
  in the image.

**The trial built by oocc** (`test/oo2/s1/`): oodos's `smoke.c`, `trial.c`, `print.c` and `s1.h`, unchanged, from the
pinned oodos; liboofs from the pinned oofs; oocc's own `crt0` head, `main816.c` (the RAM disk by `oo2_farcopy`, an
assembly helper with long addressing) and the trial's two assembly routines (`s1_putc`, `s1_asm_sum`, D9's check)
in ca65. Run by oodos's harness at the pinned commit, on kit 0.8: its checks are the acceptance.

**Measured, not gated:** liboofs's code and constants (from ld65's map), the cycles of mkfs, the inserts and the
lookups (from the markers), the stack's depth; beside vbcc's on the same kit. Calypsi's are never published.

## Tests

- `test/oo2/s1.sh`, in the gate on both machines: builds the trial with oocc, runs it on kit 0.8, and passes only if
  the harness's checks hold (COM1's lines the host's, the RAM volume byte for byte). A must-fail check: an image
  whose RAM disk write is altered by one byte must fail the comparison.
- The OO-2 library alone: a small C program on kit 0.8 printing through COM1 and returning its exit code to the
  monitor, and `fopen` failing with `ENOSYS`.
- The suites stay as they are: `native816` under run816; the 6502 runs unchanged.

## Risks

- **Bank 0 under the monitor:** the monitor's and BIOS's own bank 0 use is to check against kit 0.8's (S1 used
  `$3F00` for D and `$4000`-`$7FFF` for the stack). The trial's data must fit beside them.
- **Code size:** liboofs's code at about 124 KB under vbcc; oocc's unoptimised code may be larger (C3 is the
  optimiser). Three banks of image are the start; more if needed.
- **The harness on kit 0.8:** written for 0.5; the monitor's prompt or COM1's handling may have changed. If it needs
  changes, they are oodos's (a branch there, on the owner's word), not copied into oocc.

## Questions for the owner (2026-12-05)

1. **Where C2's programs run.**
   - (a) As BRIEF has C2 and S1 ran its trial: images the ROM monitor calls, on the emulated OO-2. OODOS `.816`
     programs come later, by one of the two roads in (b) or C4.
   - (b) Also as OODOS `.816` programs in C2: OODOS's loader grows a way to put a segment in bank 0 (a flag the
     `.816` format reserves; 2.x's interface is free until 2.0), from the pool, and oocc's data goes there. That is
     a change to oodos, on a branch there.

   **Recommended: (a).** It is the done condition as written, and what decides D2. (b) is the cheap road to oocc
   programs under OODOS, but it spends bank 0's pool (about 60 KB, shared with every program's stack) on one
   program's data; whether that, or waiting for C4, is the right road is a decision for oodos, best taken with C2's
   measurements in hand.
2. **The pins.** ooe-6502 5a43ce7 (kit oo2/0.8, test API 0.11.0) for both run816 and the trial's harness; oofs
   78042e5; oodos 20d836e for the trial's sources and harness. Each pinned in a file beside `ooe-6502.pin` and
   fetched into the cache, as ooe-6502 is.
   - (a) Yes.
   - (b) Keep run816 at 76a750d; only the trial on 0.8.

   **Recommended: (a).** One ooe-6502 for everything oocc runs.
3. **The trial's sources and harness.**
   - (a) oodos's harness and shared sources built from the pinned oodos, unchanged; oocc keeps only what is its own
     (crt0, `main816.c` with the far-copy helper, the assembly routines, the link config, the script).
   - (b) A copy of all of it in oocc.

   **Recommended: (a).** One trial, not two drifting copies; a change the harness needs is made in oodos.
4. **vbcc's yardstick.**
   - (a) Measure vbcc's `-O0` build again on kit 0.8, once, with the image on this machine, and compare oocc with
     that and with BRIEF's figures; recorded in this plan, not gated.
   - (b) Compare with BRIEF's figures (kit 0.5) only.

   **Recommended: (a).** The same kit on both sides; BRIEF's figures still show whether the kit moved anything.
5. **The OO-2's library.**
   - (a) `lib/oo2.lib` and `lib/oo2.cfg` beside `native816`'s: the same objects but crt0 and the system layer.
   - (b) One library, with the system layer and crt0 chosen at link time.

   **Recommended: (a).** A program links one library and one config, as today; the build shares the objects.
6. **`cl65 -t oo2`.**
   - (a) Not in C2: the scripts call cc65, ca65 and ld65 with `lib/oo2.cfg`, as for `native816`. The `cl65` target
     comes with `.816` programs, when the format is settled.
   - (b) In C2, for monitor images.

   **Recommended: (a).** A target name is an interface; the one users want is OODOS's.
7. **`test/misc` natively.** cc65's third test folder (BRIEF's testing section names it; C1's done condition
   didn't): about a dozen programs whose output is compared with a `.ref` file (`limits`, `sitest`,
   `struct-by-value`, the `flow-*` set), the rest compiler-message tests.
   - (a) A small unit of its own, C1(f), before C2's code: those programs natively against their `.ref`, the rest
     listed with reasons, in the gate.
   - (b) C2's first step, on this branch.
   - (c) Leave it.

   **Recommended: (a).** It finishes C1's suites, and keeps C2's branch about the OO-2.

The answers are recorded verbatim below before code.

## The owner's answers (2026-12-05)

> as recommended

1. (a): C2's programs are images the ROM monitor calls on the emulated OO-2, as S1's trial; OODOS `.816` programs
   come later, by an OODOS change or C4, decided in oodos with C2's measurements in hand.
2. (a): ooe-6502 5a43ce7 (kit oo2/0.8, test API 0.11.0) for run816 and the trial; oofs 78042e5; oodos 20d836e; each
   pinned beside `ooe-6502.pin` and fetched into the cache.
3. (a): oodos's harness and shared trial sources from the pinned oodos, unchanged; oocc keeps only its own pieces; a
   change the harness needs is made in oodos.
4. (a): vbcc's `-O0` trial measured again on kit 0.8, once, compared with oocc's and with BRIEF's figures; recorded,
   not gated.
5. (a): `lib/oo2.lib` and `lib/oo2.cfg` beside `native816`'s, the same objects but crt0 and the system layer.
6. (a): no `cl65 -t oo2` in C2.
7. (a): `test/misc` natively is a unit of its own, C1(f), before C2's code.

## Progress (2026-12-05)

Built: run816 at ooe-6502 5a43ce7 (every native suite unchanged); `lib/oo2.lib` and `lib/oo2.cfg`
(`libsrc/native816/oo2/`: crt0, the ROM's console calls, the system layer); oodos and oofs pinned
(`util/run816/{oodos,oofs}.pin`, `ci/fetch-pin.sh`); the trial (`test/oo2/s1.sh`, oocc's `main816.c` and `s1.s`) and
the library's test (`test/oo2/lib.sh`, `oo2run.cpp`), both in the gate.

**The trial passes:** built by oocc, run by oodos's harness on kit 0.8, COM1's lines are the host's and the RAM
device is the host's image byte for byte. Seen to fail: the same image against a host image with one byte changed
("1 bytes differ, the first at 1024"). The code is packed into banks 1-3 by size (oo2.cfg's CODE, CODE2, CODE3).

**Answer 4, vbcc on kit 0.8:** its trial gives BRIEF's kit-0.5 figures exactly, so the kit moved nothing.

| S1 trial, kit 0.8 | vbcc `-O0` | oocc (no optimiser yet: C3) | oocc / vbcc |
|---|---|---|---|
| liboofs's code | 123,749 bytes | 154,360 | 1.25 |
| liboofs's constants | 11,183 | 11,007 | 0.98 |
| mkfs | 2,987,480 cycles | 7,466,658 | 2.50 |
| a 4 KB create (median of 120) | 5,431,967 | 9,574,665 | 1.76 |
| a lookup (median of 120) | 184,967 | 275,129 | 1.49 |
| the whole run | 680,380,748 | 1,213,743,835 | 1.78 |
| the stack | 581 bytes | 427 | 0.73 |
| the direct page | 30 bytes changed | 16 | |

The library test: `test/oo2/c/lib.c` prints through the ROM's console, `fopen` fails with `ENOSYS`, the heap,
longs, a struct copy and a call through a pointer; seen to fail on a changed expected line and on a program that
never returns.

## Review round 1 (2026-12-05, at 3c29f5c48): the owner's disposition

> as recommended

- F1 (major) fixed: `ci/check.sh` works from an export with no origin, so `fetch-pin.sh` couldn't fetch oodos or
  oofs into an empty cache; check.sh now passes their URLs, as it does ooe-6502's.
- F2 fixed: the trial's packing counts `s1.s`'s code in bank 1.
- F3 documented: the OO-2 library's stdin is the ROM's console raw: a key at a time, not echoed, no line editing,
  Return as '\n', and no end of file. A console is OODOS's (its `CON_IN`), and monitor images are a test vehicle.
- F4 fixed: `oo2run` types keys it is given, and `test/oo2/c/exit.c` checks `exit()` from deep in the calls,
  `atexit`'s order and console input by what it prints. The status goes back to the monitor in A, which discards
  it: what the plan said of "returning its exit code" is that, untested beyond the reviewer's run.
- F5 documented: S1's constants leave 747 bytes of RAMLO free (14,357 of 15,104); an overflow fails the link
  ("RODATA overflows RAMLO"). If liboofs grows past it, the areas swap (RODATA high, DATA and BSS low).
- F6 fixed: oo2's `sys.o` depends on the native headers. F7 fixed: `remote.sh` looks up origin only for a URL not
  given. F8 fixed: `fetch-pin.sh` names its variable safely and quotes the URL.

## D2, after C2 (the owner, 2026-12-05)

> Keep vbcc for now and revisit.

With this plan's figures (oocc's code 1.25 times vbcc's `-O0`, its cycles 1.5 to 2.5 times, its stack smaller), no
optimiser yet, and oocc's programs unable to run under OODOS until its loader changes or C4 gives far data, vbcc
stays OODOS 2.x's compiler; D2 is revisited after C3. Recorded in oodos's `hw/future/oodos2.md`, D2, too.

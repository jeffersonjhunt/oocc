# A lean start for OODOS programs (oodos's ask 4) — plan

The owner's order (2026-12-07) puts this after the struct-rvalue unit (N4) and before the unused-variable warning.
It needs the owner's answers before any code. Tier `undeployed`, class `behaviour`. One branch (`feat/lean-start`),
both gates (x86-64 on the build host), and one adversarial review.

## The ask

oodos says each program built with oocc carries about 20 KB of start-up it doesn't use (`hw/future/d2-switch.md`
in oodos, about 83 pages at their 277095b). They call it "wanted, not needed", and they want it before the D2
switch.

## What a program links today

These are measured at main abff4c2a2 with `cl65 -t oodos -O -m`. `-t oodos` is large-model only.

- **`int main(void) { return 0; }` comes to 17,159 bytes.**
  - LIBCODE is 10,224 bytes, RODATA 2,763, DATA 1,935 and BSS 2,193.
  - The program's own code is 44 bytes.
- **A program that makes one OS call** through `<oodos.h>` is the same plus 23 bytes.
- **Where it comes from.** The program uses none of it. It arrives along three paths:
  1. crt0 → `exit()` → `_Exit` → `_PDCLIB_closeall` → `fclose`.
     - That brings in stdio's flush and close code: 1,216 bytes.
     - It brings in `_PDCLIB_stdinit`: 5,438 bytes. That module holds three 256-byte stream buffers, the ctype
       table, the locale, the strerror messages and the time names.
     - Through `free`, it brings in the heap: 4,489 bytes.
  2. crt0 → `_oocc_args` (argv) → `sys.o`, the whole system layer of console, files and time: 5,020 bytes.
  3. `exit` → `__callr0` → `rt816`: 409 bytes.
- **What oodos's programs use.** The shell (`oodos2/shell/*.c`) and the ten test programs (`test/oo2/progs/*.c`)
  include only `os.h` and `<string.h>`.
  - They call `memcpy`, `memset` and `memcmp`.
  - They use `main(void)`, read the command line with `proc_args()`, and end by returning or with `os_exit()`.
  - None of them uses printf, malloc, atexit or argv.
- **The shell, built with oocc:** 275 pages with today's start, 210 with a lean one. That saves 65 pages, 16.6 KB.
- **What OODOS gives a program at entry,** from oodos's Programmer's Guide, chapter 2:
  - D, DBR and S are already set, and BSS is already zeroed;
  - A holds the process ID, and X:Y point to the command line.

  On exit, OS_EXIT or an RTL, OODOS closes the program's files and frees its memory. So the only work a C exit must
  do is flush buffered output.

## The approaches

- **(a) A second start, `crt0-lean`,** chosen by the program.
  - It is 25 bytes, and the empty program comes to 35.
  - **The catch:** `main(int argc, char **argv)` silently gets argc 0. printf, exit or atexit fail to link with
    a confusing message ("Duplicate external identifier: '_oodos_pid'").
- **(b) The existing start made lean for every program.** There are two changes.
  1. `_Exit` flushes and closes the streams through a hook. The hook is set only when a stream is written or
     opened, through `_PDCLIB_prepwrite`, `fopen` and `tmpfile`. A program that never writes to a stream doesn't
     link stdio.
  2. The argv parser moves out of `sys.o` into its own module, which is linked only when `main` takes
     parameters (question 2).

  Measured with prototypes, the empty program is 685 bytes and the shell 211 pages, one more than (a). printf,
  exit, atexit and return from main all keep working, in the same order, and nothing in C changes.

  **The new risk:** a write path that skipped the hook would lose its output at exit. The output comparisons in
  `test/oodos/suites.sh` would catch that, and so will a check written for it.
- **(c) The freestanding library plus a tiny start.** It is as small as (a). But `<oodos.h>`'s `oodos_call`,
  malloc, ctype and exit are missing from it, so it's too narrow for programs.

**Recommended: (b).** Every OODOS program is lean without having to choose. Programs that use stdio keep working,
and no program gets a trap.

## Kept as they are

- The model mark, `__oocc_model_large` (spec 9.1).
- DBR as the data bank whenever C runs (9.3, 9.7). OODOS sets it, and OS_CALL keeps D and DBR (9.8).
- Native mode, 16-bit registers and decimal clear at every call (section 1).
- `clock()`'s start time. `_oodos_ms0` is set inside the argv parser today (`sys.c:422`), so it moves into crt0.
- argv, when a program has it, as an array of 4-byte pointers (9.7).
- The 6502 targets, which are untouched.

## Checks

- **Sizes, recorded in the plan, not pinned in a test:** the empty program, the one-call program and the shell.
- **New OODOS programs under the existing suite** (`test/oodos/suites.sh`):
  - `main(void)` that returns 7: the exit status is 7, and the map holds no `fclose`, `heap` or `sys`;
  - `main(int argc, char **argv)` that prints its arguments: the output is right, and the argv module is linked;
  - printf with no newline at the end, then a return from main: the output still appears, flushed at exit;
  - the same, ending with `exit(3)` and with an `atexit` function that prints: the order is the atexit output, then
    the flush, then status 3;
  - `fopen` and a write to a file, without closing it: the file holds the data after exit;
  - `clock()` counting from start-up.

  Each must be seen to fail against a deliberately broken hook.
- The run816 and OO-2 suites stay green unchanged, which matters under question 3.

## Questions for the owner

1. **The approach.** **Recommended: (b), every program lean automatically.** (a) would be about a day sooner,
   but it carries the argc-0 trap and a confusing link error.
2. **argv.** ld65 has no weak references, so argv can be linked in only by something that imports it.
   - **Recommended:** the compiler imports the argv start-up only when `main` takes parameters. cc65 already has
     this mechanism (`g_importmainargs`), switched off for the native back end. A `main(void)` program then
     carries no argv code.
   - The alternative is always linking the split argv module: about 1.3 KB per program, and simpler.
3. **Where the exit hook goes.** `_Exit` is shared by the run816, OO-2 and OODOS libraries.
   - **Recommended:** all three. That keeps one `_Exit` and one behaviour, and every existing suite tests it. It
     makes every native program smaller, not only OODOS's.
   - The alternative is an OODOS-only `_Exit`.
4. **Splitting `_PDCLIB_stdinit`.** Today a program that calls only `isdigit` or `strerror` still pulls in the
   stream buffers: 5.4 KB.
   - **Recommended:** split it in this unit, putting the ctype tables, the locale, the messages and the stream
     buffers in modules of their own. That is the same job of cutting what a program pays for.
   - The alternative is a later unit.

For oodos (no answer needed now): the empty LIBCODE segment of a program that uses no library code gives an ld65
warning. The config marks it `optional = yes`, so there is no warning.

Say "as recommended", or answer by number. The answers are recorded below, verbatim, before any code.

## The owner's answers (2026-12-07)

"as recommended"

1. (b): every OODOS program lean automatically. `_Exit` flushes and closes streams through a hook that only
   opening or writing a stream sets; the argv parser is a module of its own.
2. argv on demand: the compiler imports the argv start-up only when `main` takes parameters (`g_importmainargs`,
   switched on for the native back end).
3. The exit hook in all three native libraries: run816, OO-2 and OODOS.
4. `_PDCLIB_stdinit` split in this unit: the ctype tables, the locale, the messages and the stream buffers in
   modules of their own.

The build starts once the struct-rvalue unit (N4) has merged, in the owner's order.

## Progress

**Built on `feat/lean-start`** (2026-12-07), after merging main (c93595f91). Every part of the owner's four answers
is in; two existing checks then failed, and are the owner's to decide (**Open**, below).

### What was built

1. **`_PDCLIB_stdinit` split** (answer 4). The "C" locale's data is in five modules of its own:
   `_PDCLIB_lc_ctype.c`, `_PDCLIB_lc_collate.c`, `_PDCLIB_lconv.c`, `_PDCLIB_lc_messages.c`, `_PDCLIB_lc_time.c`
   (`platform/oocc/functions/_PDCLIB/`). `_PDCLIB_stdinit.c` keeps the streams and their buffers.
2. **The exit hook** (answers 1 and 3), in every native library. `_Exit()` calls `_PDCLIB_closeall_hook`, null until
   `_PDCLIB_prepwrite()`, `fopen()` or `freopen()` sets it to `_PDCLIB_closeall`. `tmpfile()` opens through `fopen()`,
   so it needs nothing of its own. `freopen()` is beside `fopen()` as the other way to open a stream.
3. **argv on demand** (answer 2), OODOS's library:
   - The compiler force-imports `initmainargs` for a `main` with parameters (`g_importmainargs`, no longer skipped
     natively), and exports a `main` without them as `__oocc_main` too (`g_mainnoargs`:
     `.export __oocc_main := _main`).
   - OODOS's crt0 calls `__oocc_main`. A `main(void)` program meets it itself. Otherwise `mainargs.s`, the one module
     in `oodos.lib` exporting `__oocc_main` and `initmainargs`, is linked with the parser, `args.c` (out of `sys.c`).
     It calls `_oocc_args` and `main(argc, argv)`.
   - Why this design: ld65 has no weak references, and a library module is linked for any open import it can meet,
     in the library's order. Two crt0 objects, one with argv, would both export `start`, which `oodos.cfg`'s entry
     imports, and `_oocc_exit`, which `_PDCLIB_Exit` imports, so which one came in would depend on the order of the
     archive and of the passes, and some programs would link both. Here each symbol has one exporter in the library,
     and the main object meets the import itself when it doesn't want argv. A `main` the compiler didn't see (in
     assembly) gets argv, as before.
   - The first try was a constructor (`.constructor initmainargs`, oodos.cfg's `CONDES`), cc65's own pattern. Its
     table entries are 2 bytes, which is a range error for code above bank 0 in any format but `.816`:
     `test/oodos/ld65.sh`'s cross-check with oodos's `mk816.py` (a plain link at each bank) failed, ld65 stopping on a
     precondition. It was replaced (b43f97217).
   - `clock()`'s start: crt0 reads `TM_MS` into `_oodos_ms0` itself, before main, with or without argv.
   - run816's and the OO-2's crt0 always pass `argc` and `argv` as before, and export `initmainargs` as an absolute
     mark for the compiler's import. Only OODOS's argv is on demand; run816's could follow the same way.
4. **`oodos.cfg`**: `LIBCODE` is `optional = yes`.

### Sizes

Measured with the investigation's method: `cc65 --native816 -O` (`--data-model large -D __OODOS__` for OODOS),
`ca65`, `ld65 -m` with each library and config, and the segments summed from the map. Bytes in memory, BSS included.
"Pages" are OODOS's 256-byte units, code, library code and data each rounded up. The shell is oodos's
`oodos2/shell/*.c` and `oodos2/lib/os.c` (fb60b5c), with the investigation's ca65 `os_call`.

| Program | Before (main c93595f91) | Split stdinit | + the exit hook | + argv on demand (final) |
|---|---|---|---|---|
| OODOS `main(void) { return 0; }` | 17,159 (68 pages) | 12,586 (51) | 5,884 (25) | **726 (4)** |
| OODOS, one `oodos_call` | 17,182 (68) | 12,609 (51) | 5,907 (25) | **775 (5)** |
| oodos's shell | 70,134 (275) | 65,561 (257) | 58,920 (232) | **53,809 (212)** |
| run816, small model, empty | 9,642 | 5,453 | 2,011 | **2,011** |
| run816, large model, empty | 11,830 | 7,257 | 2,192 | **2,192** |

The final empty OODOS program is 47 bytes of code (crt0 and main), 503 of library code (`exit`, `_Exit`,
`_PDCLIB_Exit`, `rt816`) and 176 of data (the `atexit` table). The shell saves 63 pages, 16.1 KB; the investigation's
prototype gave 211.

### Checks

New programs, in `test/oocc/lean/` (shared) and `test/oodos/lean/` (OODOS's own):

| Check | Where | Seen to fail by |
|---|---|---|
| printf with no newline, then return | run816 (`run.sh`, both models), OO-2 (`lib.sh`), OODOS (`run.sh`, against gcc) | `_PDCLIB_prepwrite` not setting the hook: output empty in all three |
| `exit(3)` with an atexit function that prints: main's output, then the atexit function's, then status 3 | the same | the same |
| the only write is an atexit function's; status 5 | the same | the same |
| `fopen`, a write, never closed: the file holds it | run816 (the file read back), OODOS (`CAT.816` run after) | `_Exit` not calling the hook: the file empty |
| `main(void)` returning 7: status 7; the map has no `fclose`, heap, `sys`, `args` or `mainargs` | all three (status: run816, OODOS); the map: OODOS | the map of main c93595f91's library (fclose.o, heap.o, sys.o); and `main(void)` built without the compiler's alias (args.o, mainargs.o) |
| an argv printer, `main(argc, argv)`; its map has `args.o` and `mainargs.o` | OODOS, against gcc | (`FIRST args` covers argv as before) |
| `clock()` under a quarter second at main's start, and counting | OODOS, against gcc | crt0 not storing `_oodos_ms0`: "a quarter of a second or more" |

The OO-2's monitor doesn't show a program's status, so the OO-2 checks output only. Each break was made in the
library, the suites run, and the file restored from git.

### Open: two existing checks fail with the smaller data segment

Both follow from the data shrinking (the stdinit split and the hook), not from a fault in either; neither is worked
around here.

1. **`test/oodos/run.sh`, `FIRST.816 heap`: "the first arena in the data bank: FAILED".** heap.c asks OODOS for its
   first 16-page arena in the data segment's bank (`MAF_INBANK`), and takes one anywhere when that fails. FIRST's
   data segment went from 37 pages to 24 (and the runner's shrank too), and OODOS now places it in a bank without 16
   free pages after it. With 6,000 bytes of padding added to `first.c`'s data (a scratch copy), the check passes
   again. The library does as designed; the check asserts where OODOS puts segments.
2. **`test/oocc/val.sh`, large model (plain and `-O`): `bss-name-decl` exits 1.** It returns
   `(unsigned) &n >= 0x100 ? 0 : 1`, to see that `n` isn't in the zero page. In the large model the cast keeps the
   address within the data bank, and with RODATA and DATA smaller, `n` is now below $100 there. The test assumes the
   small model, as val.sh's `LARGE_MODEL` list records for others.

### Suites (arm64, this worktree, before the gates)

- Green: `test/oocc/run.sh` (70 each, both models, plain and `-O`), `val.sh` small (290), `ref.sh` (54, all four),
  `misc.sh` (20, all four), `pdclib.sh` (156, or 160 small with `-O`), `split.sh`, `large/run.sh` (45), `free/run.sh`,
  `free/link.sh`, `irq/run.sh`, `test/oo2/lib.sh` (7, all four), the OO-2 S1 image in both models,
  `test/oodos/ld65.sh` (12), `osh.sh`, and `test/oodos/suites.sh` in full (282 test/val and 54 test/ref under OODOS,
  `bss-name-decl` among them).
- Failing: `val.sh` large (plain and `-O`): `bss-name-decl`; `test/oodos/run.sh`: `FIRST heap`'s arena check
  (Open, above). Every new lean-start check passes.
- The 6502 compiler's output is unchanged: test/val's and test/ref's 374 programs compiled `-t c64 -O` by the
  compiler before and after give the same assembly.
- The gates were not run: both would stop at `test/oodos/run.sh`.

## The owner's answers on the build (2026-12-07)

"as recommended"

1. **FIRST.816 heap:** the check stays. heap.c steps down through 16, 8, 4, 2 and 1 pages in the data segment's bank
   (`MAF_INBANK`) before it takes an arena anywhere else.
2. **val.sh `bss-name-decl`:** on the large model's list of exceptions, with the reason: `(unsigned)&n` keeps only the
   address within the data bank, and with the data now small `n` is below $100 there. The test assumes the small
   model.
3. **argv on demand:** OODOS only. run816 and the OO-2 go on passing argv always.
4. **The mechanism is confirmed:** the `__oocc_main` alias that a `main` without parameters exports, with the forced
   import of `initmainargs`.

### After the owner's answers on the build

- **The heap** (e764928c5): `NewArena` asks for 16, 8, 4, 2, then 1 page in the data bank, as long as the arena
  still holds the block asked for, then for 16 pages anywhere. An arena's extent is its `End`. `HEAPBANK.816`
  (`test/oodos/lean/heapbank.c`) makes the case itself: it leaves its data bank one free page and no run of 16, and
  `malloc(10)` must land there, `malloc(300)` elsewhere. It fails against the old `heap.c` ("malloc(10) in the data
  bank: no"), as FIRST's check did. Both pass now, and FIRST's check is unchanged.
- **`bss-name-decl`** (bc8df5e1c) is on the large model's list (exit 1). Under OODOS it is not run: its address within
  the bank depends on where the loader puts the data segment.
- **diff.sh**, seeds 839001-840000, 500 of them promoted: small, 1000 agreed, 0 failed (488 promoted); large, the
  same.
- **The gates at bc8df5e1c:** arm64 "oocc ci PASSED: bc8df5e1c on aarch64", 264 s; x86-64 on the build host "oocc ci PASSED:
  bc8df5e1c on x86_64", 315 s.

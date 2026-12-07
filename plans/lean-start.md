# A lean start for OODOS programs (oodos's ask 4) — plan

The owner's order (2026-12-07) puts this after the struct-rvalue unit (N4) and before the unused-variable warning.
It needs the owner's answers before any code. Tier `undeployed`, class `behaviour`. One branch (`feat/lean-start`),
both gates (x86-64 on ren), and one adversarial review.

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

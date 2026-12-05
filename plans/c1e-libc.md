# C1(e): `test/val` and `test/ref` whole — plan

Unit C1(e) of plans/c1-codegen.md: the C library (the owner's answer 2 there: a small C library written in C and
compiled by oocc, with `setjmp`, the runtime helpers and the I/O stubs in assembly, scoped to what the suite
uses), run816's host I/O (C0's F1), and the 6502 runs unchanged.

**Done when** (BRIEF's C1 done condition): cc65's `test/val` and `test/ref` pass natively in run816, but for the
programs this plan leaves out, each with its reason (question 3); the 6502 runs keep passing. Tier `undeployed`,
class `behaviour`: one gate per branch on arm64 and x86-64, one review round per branch.

## What was found before planning (2026-12-04)

Every program in `test/val` (318) and `test/ref` (61) was compiled natively with cc65's own headers:

- **62 compile today; 317 don't.** 310 stop at a call to a variadic function (`printf`: 284 programs use it,
  mostly only to report a failure). cc65 goes on parsing after that error and reports the rest as syntax errors, so
  whatever lies behind the variadic call is hidden until calls to variadic functions are built.
- **The other compiler gaps found:**
  - calls without a prototype (14 programs, the old `cq*` tests among them);
  - variadic function definitions with `stdarg.h` (4);
  - an internal error, "a char pushed as a char made a long" (`cq714b`).
  - Computed goto (3) and wrapped calls (3) are the ones C1(b) ruled 6502-specific.
- **The library the suite uses** (programs per function):
  - `stdio`: `printf` 284, `sprintf` 12, `fprintf` 9, `fopen` 10, `fclose` 11, `fgets` 3, `fread`/`fwrite` 3,
    `remove` 4, `ungetc` 2, and `putchar`, `puts`, `fputs`, `fputc`, `feof`, `ferror`, `fflush`;
  - `string`: `memcmp` 22, `memcpy` 19, `strcmp` 16, `strlen` 15, `memset` 12, and 15 more;
  - `stdlib`: `malloc`/`free` 8, `exit` 8, `atoi` 6, `div` 6, `strtol`/`strtoul`, `abs`, `rand`, `abort`;
  - and `ctype`, `assert` 5, `errno` 22, `time` 13, `setjmp`, `signal`, and `conio`'s `clrscr` (16 programs).
- **`test/ref` needs files.** Its programs' standard output is compared with that of the same program built by the
  host's gcc. Ten programs open files (`cf.c` reads `cf.in`; the `test_f*` programs write and read back their own).
  run816 has an ACIA for output only: no files, no stderr, no input.
- **ooe-6502's test API can't stop the CPU to serve a host call and go on**: STP ends a run, and nothing sets the
  registers or resumes. Between run slices, though, run816 can read and write memory (`read_physical`,
  `write_physical`).
- **cc65's own `stdarg.h` is 6502-specific.** It assumes the 6502 calling convention's argument layout, so the
  native back end needs its own. Most of cc65's other headers are plain C and serve as they are.
- **Two programs convert between function pointers and data pointers** (`test/ref/cvt.c`: `p = P; P = p`;
  `test/val/nullptr.c`: `(struct S*)&func`). These are refused natively by C1(d)'s answer 1.
- **Programs that test the 6502 itself or cc65's 6502 library:**
  - 18 programs with 6502 inline assembly or cc65's register pseudo-variables (`__AX__`);
  - `lib_runtime_*`, which test cc65's 6502 runtime helpers;
  - the decompressors `lz4`, `lzsa1`, `lzsa2`, `zx02`, `zx02_fast`, which test cc65's 6502 assembly routines;
  - `jmp-callax` and the trampoline programs.

## The work

| Part | What | Tested by |
|---|---|---|
| 1. Variadic calls and functions | every argument stacked (spec section 3: a variadic call passes nothing in A); `stdarg.h` natively (`va_start`, `va_arg`, `va_end` over the stacked slots); variadic function definitions | `test/oocc/c` tests: `int`, `long`, pointer and `char` arguments through `va_arg`, nested `va_list`s, a variadic call through a pointer |
| 2. Calls without a prototype | arguments promoted (`char` to `int`) and passed as a prototyped call would pass them; then the remaining compiler gaps that parts 1 and 2 uncover | `cq*` and the others named above |
| 3. The C library | `libsrc/native816/` (question 2), its C from question 5: compiled by oocc, assembly where C can't do it (`setjmp`/`longjmp`, crt0, the helpers in `rt816.s`); `printf` and family, `string`, `ctype`, `stdlib` (`malloc` on a heap between BSS and the stack), `assert`, `errno`, `exit`/`atexit`, `conio`'s `clrscr`/`cgetc` as stubs | library tests in `test/oocc/c`; `test/val` |
| 4. run816's host I/O | question 4: files (open, close, read, write, seek, remove), stderr and stdin, and the time | run816's self-test; `test/ref` |
| 5. `stdio` on files | `FILE`, `fopen` … `fclose`, buffering, `fgets`, `ungetc`, `fseek`/`rewind` over part 4 | `test/ref`'s file programs |
| 6. The suites | `test/oocc/val.sh` runs every `test/val` program but those left out; a new `test/oocc/ref.sh` compares `test/ref`'s output with the host gcc's (as `test/ref/Makefile` does); both in `ci/check.sh`. Each program runs once: natively `-O` is ignored, so upstream's nine-option matrix would run the same code nine times | the lists; a must-fail case for each script |

Parts 1-3 and 6's `test/val` half form the first branch, and parts 4-5 and `test/ref` the second (question 1).

## Risks

- **What the variadic call hides.** 310 programs stop at it, and the next gap behind it is unknown until part 1
  is built. Part 2 is open-ended on purpose: each newly found gap is built, or the program moves to the
  left-out list with a reason (question 3), never left failing.
- **The library is compiled by the compiler under test.** A library bug and a compiler bug look the same from a
  failing `test/val` program. The library gets its own small tests, and `test/ref`'s comparison with gcc catches
  a `printf` that is wrong in the same way everywhere.
- **Spinning for host I/O (question 4 (a))** costs cycles counted against run816's `-x` limit; the limits are
  set from measured runs.

## Questions for the owner (2026-12-04)

1. **Split C1(e) into two branches?**
   - (a) C1(e1): variadic calls and functions, calls without a prototype, the library without files, and
     `test/val`. Then C1(e2): run816's host I/O, `stdio` on files, and `test/ref`.
   - (b) One branch.

   **Recommended: (a).** Each half is a full unit: about 300 programs to bring up, a library, and an emulator
   change. Two gates and two reviews keep each review to something a reviewer can hold. (e1) is useful on its own:
   `test/val` is the larger suite.
2. **Where the library lives.**
   - (a) `libsrc/native816/`, built by `make -C libsrc native816` into `lib/native816.lib` (ar65), compiled by oocc
     itself. crt0, `rt816.s` and the linker config move there from `test/oocc/run816/`. Native header overrides go
     in `include/native816/` (`stdarg.h`, and any other header that turns out 6502-specific); the native scripts
     search it before `include/`.
   - (b) Keep everything under `test/oocc/` until C2.

   **Recommended: (a).** The C1(b) answer kept the runtime in `test/oocc/run816` "until C1(e)", and this is that
   point. It is the place cc65's own libraries are built, and C2's OODOS libc grows from it. Wiring it into
   `cl65 -t oo2` is C2's work, not this unit's.
3. **Which programs are left out of the native runs.** A program is left out only for one of these reasons. Each
   one is listed in this file with its reason, and everything else must pass.
   - (i) It tests the 6502 or cc65's 6502 library: inline 6502 assembly, `__AX__` and the other register
     pseudo-variables, `lib_runtime_*`, the decompressors, `jmp-callax`, the trampolines.
   - (ii) It uses computed goto or wrapped calls, which C1(b) ruled 6502-only.
   - (iii) It converts between function pointers and data pointers, which C1(d)'s answer 1 makes an error:
     `cvt.c` and `nullptr.c`.

   Programs that only call `clrscr` (16 of them) stay in: a stub serves them. **Recommended: yes**, with these
   three reasons and no others without asking you.
4. **How run816 serves host I/O** (files, stderr, stdin, time). The emulator can't pause the CPU for a host call.
   - (a) A mailbox in RAM. The library writes a request there, sets a flag, and spins until run816, checking
     between short run slices, does the work and clears the flag. This changes nothing in ooe-6502.
   - (b) A host-call hook added to ooe-6502's test API, built on a branch there with your approval, with run816's
     pin moved to it. This is cleaner (no spinning), but it changes your other repo.
   - (c) No host I/O: leave `test/ref`'s file programs out.

   **Recommended: (a)** for C1(e2), with the mailbox in bank 15 so it stays out of C's memory. If spinning proves
   slow, (b) can replace it later behind the same library calls.

5. **Where the library's C comes from** (asked by the owner, 2026-12-04: can an existing library be used rather
   than writing one?). Any borrowed code has to compile with cc65's front end, which has C89, some C99, no `long
   long` and no floating-point arithmetic. It also has to carry a licence that suits a library linked into every
   OODOS program.
   - (a) Port **PDCLib** (public domain, CC0). It is built to be ported: one small platform layer holds the I/O,
     which is where run816's host calls (and later OODOS) go. Its `long long` and floating-point parts are switched
     off. cc65's own C sources in `libsrc/common` (zlib) are used where they fit.
   - (b) A small embedded `printf` (mpaland/printf or eyalroz/printf, MIT) with our own C for the rest.
   - (c) Write it all ourselves.

   Ruled out: glibc and musl (they assume 32-bit `int` and Linux); newlib and picolibc (mixed licences, and they
   lean on GCC extensions); SDCC's, ELKS's and Fuzix's libraries (GPL or LGPL); avr-libc (AVR assembly).
   **Recommended: (a).** It means less code to write, and a real third-party library tests the compiler harder
   than our own would. If PDCLib's `printf` proves hard to trim, (b)'s `printf` replaces it. Floating point is
   switched off, not removed, for stage CF (BRIEF.md).

The answers are recorded verbatim below before code.

## The owner's answers (2026-12-04)

> go with your recommendations

1. (a): two branches. C1(e1), this branch (`feat/c1e-libc`), is variadic calls and functions, calls without a
   prototype, the library without files, and `test/val`. C1(e2), a branch of its own after (e1) merges, is run816's
   host I/O, `stdio` on files, and `test/ref`.
2. (a): the library goes in `libsrc/native816/`, built into `lib/native816.lib` by oocc. crt0, `rt816.s` and the
   linker config move there, and native header overrides go in `include/native816/`.
3. Yes: a program is left out only for (i) testing the 6502 or cc65's 6502 library, (ii) computed goto or wrapped
   calls, or (iii) converting between function and data pointers. Each is listed here with its reason, and any
   other reason goes to the owner first. The `clrscr` programs stay in, with stubs.
4. (a): a mailbox in RAM (bank 15), served by run816 between run slices. This is C1(e2)'s.
5. (a): port PDCLib, with `long long` and floating point switched off and not removed, and cc65's own C sources
   where they fit.

Before these answers, the owner asked how cc65 managed without floating point and whether an existing library
could serve. That led to stage CF in BRIEF.md (floating point, using the OOAP when fitted) and to question 5.

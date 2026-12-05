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

## Progress (2026-12-04)

Parts 1-3 are built, on `feat/c1e-libc`:
- **Variadic calls and functions, calls without a prototype** (parts 1-2): every argument built in a frame
  reserved before the arguments are evaluated; `va_list` over the stacked slots; `main(int argc, char** argv)`.
- **The library** (part 3), `lib/native816.lib`, compiled by oocc (answer 2): PDCLib, altered and marked
  (`libsrc/native816/pdclib/README-oocc.md`: three switches of oocc's leave out `long long`, floating point and
  the 8-byte structs passed by value; two PDCLib bugs that show only with a 16-bit `int` or an unsigned `char`
  fixed); its platform glue over a system layer (`libsrc/native816/sys`: the ACIA now, run816's mailbox in
  C1(e2)); `malloc` and its family; cc65's time functions in C (from cc65's last C versions, with a 2100 bug
  in them fixed as cc65's assembly fixed it); `setjmp`/`longjmp`; conio stubs. crt0 passes main's result to
  `exit()`. The library's code has bank 2 to itself in run816's layout, so a program's code has bank 1.
- **Tests:** `test/oocc/c` gains `varargs`, `setjmp`, `heap`, `mainargs` and `atexit` (31 tests pass), each
  shown to fail with what it guards broken; `test/oocc/pdclib.sh` runs PDCLib's own test drivers natively
  (118 pass; 46 listed with reasons: files, PDCLib's tested-elsewhere markers, 64-bit `intmax_t`, and the
  `printf` drivers, whose cases assume a 32-bit `int`).

**`test/val` natively: 268 of 318 pass.** The other 50:

| Why | Programs |
|---|---|
| Answer 3 (i): inline 6502 assembly or cc65's 6502 routines | `booltrans`, `bug2748`, `bug2811`, `bug897`, `optimizer-bug-pr2262`, `optshift`, `pr2951`, `shift-test`; the decompressors `lz4`, `lzsa1`, `lzsa2`, `zx02`, `zx02_fast`; `jmp-callax` |
| Answer 3 (ii): computed goto, wrapped calls | `bug1209-ind-goto-rev`, `bug1211-ice-move-refs-1`, `computedgoto`, `trampoline`, `trampoline-params`, `trampoline-varargs` |
| Answer 3 (iii): function and data pointers | `nullptr` |
| Files: C1(e2) (answer 1) | `remove` |
| Question 6: cc65's library beyond C | `bzero`, `stpcpy`, `strnicmp-test`, `strstr-test`, `lib_common_strdup`, `lib_common_strndup`, `lib_common_strnlen`, `lib_common_ctype` (`isascii`), `lib_common_htons`, `lib_common_htonl`, `lib_common_pmemalign`, `lib_common_malloc` (`_heapmaxavail`), `lib_common_mulxx` (`mul20`, `mul40`), `constexpr` (`close`); and cc65's choices where C leaves one: `rand` (cc65's sequence), `signal-test` (`SIG_DFL` ignores `SIGILL`), `snprintf-test` (errors for `n > INT_MAX` and a null buffer), `lib_common_realloc` (a block grown in place) |
| Question 7: the test is wrong | `lib_common_strrchr`, `lib_common_strlen` |
| Question 8: the 6502's zero page | `bss-name`, `bug2207`, `bug2608` |
| Question 9: more code than a bank holds | `compare-rev12`, `compare-rev31`, `compare-rev32`, `compare-rev34`, `compare-rev51` |

## Questions for the owner, from the `test/val` run (2026-12-04)

Answer 3 allows no reason to leave a program out but its three without asking you; these four are those.

6. **cc65's library beyond C** (18 programs). They call functions cc65's library has and C's doesn't, or check
   cc65's choice where C leaves one open.
   - (a) The native library provides them all, in C, declared through PDCLib's extension hooks (headers of
     oocc's in `include/native816/oocc/`, PDCLib's own unchanged): `strdup`, `strndup`, `strnlen`, `stpcpy`,
     `bzero`, `strcasecmp`/`strncasecmp`/`stricmp`/`strnicmp`, `strcasestr`, `isascii`, `htons`/`htonl`/
     `ntohs`/`ntohl` (a plain-C `arpa/inet.h` natively: cc65's has 6502 assembly in it), `posix_memalign`,
     `_heapmaxavail`/`_heapmemavail`, `mul20`/`mul40`, `close`/`unlink` over the system layer; and cc65's
     choices: `rand`'s sequence, `SIG_DFL` ignoring a signal, `snprintf`'s two errors, `realloc` growing in
     place.
   - (b) Only those found beyond cc65 too (POSIX's: the string functions, `htons` and kin, `posix_memalign`,
     `close`/`unlink`, and `snprintf`'s `EOVERFLOW`); cc65's own (`mul20`/`mul40`, `_heapmaxavail`, `rand`'s
     sequence, `SIG_DFL`, `realloc` in place, a null buffer) left out under (i).
   - (c) None: all 18 left out under (i), as tests of cc65's 6502 library.

   **Recommended: (a).** About 300 lines of C, each choice C allows; a program written for cc65 then builds
   natively as it is, and C2's OODOS library starts with cc65's interface.
7. **Two tests that are wrong.** `lib_common_strrchr` expects `strrchr(s, '\0')` to give NULL, as cc65's 6502
   library does: C says it gives the terminator, as PDCLib does. `lib_common_strlen` fills 699 bytes and
   expects a length of 700, so it reads a byte it never wrote; sim65's memory starts at `$FF`, run816's at 0.
   Both shown in sim65.
   - (a) Leave both out natively for that reason, and note both in `UPSTREAM-BUGS.md` (cc65's `strrchr`, and the
     test that reads memory it never wrote).
   - (b) Make the native library's `strrchr` match cc65's, and run816's memory start as sim65's.

   **Recommended: (a).** (b) puts a bug in the native library and makes a test pass by luck.
8. **The 6502's zero page** (3 programs: `#pragma bss-name`/`data-name` to `"ZEROPAGE"`; `bug2608` also checks
   that the address is below 256). Natively the direct page is C's and moves with D (spec section 5), so data
   can't be put there.
   - (a) Leave them out under (i): they test the 6502's zero page.
   - (b) Natively, give the `ZEROPAGE` segment ordinary memory in bank 0, reached by absolute addressing:
     `bss-name` and `bug2207` would pass, `bug2608` still left out.

   **Recommended: (a).** A program that asks for the zero page wants fast access, which (b) would quietly not
   give; C3 or C2 can decide what a fast-data pragma means natively.
9. **More code than a bank holds** (5 `compare-rev` programs: 75 to 91 KB of code from one file, unoptimised;
   `compare-rev12`'s own code is 66,946 bytes). A function can't cross a bank, and ld65 can't split one
   segment across banks.
   - (a) Leave them out until C3 (the optimiser), and run them again there.
   - (b) Now: the compiler starts a new code segment (`CODE2`, `CODE3` ...) between functions when a file's
     code nears a bank, and run816's layout gives each a bank.

   **Recommended: (a).** These are generated stress tests; ordinary files are far smaller. If C3's code still
   doesn't fit, (b) belongs with C4's large model.

The answers are recorded verbatim below before code.

## The owner's answers to questions 6-9 (2026-12-04)

Before answering, the owner asked whether oocc will stay bound to 64 KB: told that only a single function must
fit a bank (the 65816 doesn't carry the program counter into the next bank) and the stack and direct page stay
in bank 0; a file's code past a bank is the linker's limit (question 9's (b)), and data past bank 0 is C4's large
model.

> go with your recommendations

6. (a): the native library provides cc65's extensions the 18 programs use, in C, declared through PDCLib's
   extension hooks, and makes cc65's choices where C leaves them open.
7. (a): `lib_common_strrchr` and `lib_common_strlen` are left out natively as wrong tests; both are noted in
   `UPSTREAM-BUGS.md`.
8. (a): `bss-name`, `bug2207` and `bug2608` are left out under (i), as tests of the 6502's zero page.
9. (a): the five `compare-rev` programs are left out until C3, and run again there.

## After answers 6-9 (2026-12-04)

Built: cc65's functions beyond C (`libsrc/native816/cc65`, `stdlib/heap.c`, headers in
`include/native816/oocc` and `include/native816/arpa/inet.h`), and cc65's choices: `rand()`'s sequence, `SIG_DFL`
ignoring all but `SIGABRT`, `snprintf()`'s two errors, `realloc()` growing in place and giving back a shrunk
block's end. One PDCLib bug found on the way and fixed: `snprintf()` left its output unterminated when the cut
fell in plain text (`README-oocc.md`).

**`test/val` natively: 286 of 318 pass**, every one of them now run by `test/oocc/val.sh` in the gate; the 32
it lists are those of answers 3, 4 and 7-9, but:
- `compare-rev34` and `compare-rev51` now fit and pass (the library's code went to bank 2), so answer 9 leaves
  out three.
- `lib_common_strnlen` has `lib_common_strlen`'s fault exactly (699 bytes written, a length of 700 expected),
  hidden until `strnlen` existed: it is listed under answer 7 with it. The owner hasn't named it; question 10
  asks.
- `lib_common_ctype` needs question 11.

## Questions for the owner (2026-12-04)

10. **`lib_common_strnlen`** reads the byte it never wrote, as `lib_common_strlen` does. **Recommended:** left
    out with it under answer 7, and noted with it in `UPSTREAM-BUGS.md` (done so; one word undoes it).
11. **`lib_common_ctype`** checks cc65's classification of the characters C leaves to the implementation: DEL
    (127) as printing, punctuation and space but not control, and 128 to 255 as printing and punctuation, for its
    targets' character sets (PETSCII and the like). PDCLib's "C" locale is ASCII's: DEL a control character,
    128 to 255 none of the classes. `isascii`, added under answer 6, passes it.
    - (a) Keep ASCII's classification natively and leave the program out: what it checks is the 6502 targets'
      character sets, and the native machine's own (C2's OODOS) isn't settled.
    - (b) Classify as cc65 does natively, in PDCLib's locale table.

    **Recommended: (a).** (b) would make `isprint(0x80)` true and `iscntrl(127)` false for every native program,
    to match character sets the 65816 machine needn't have; C2 can revisit with OODOS's character set.

12. (Added after the gate failed in upstream's style check on two of PDCLib's files as published: trailing
    spaces in `_PDCLIB_bigint_from_pow10.c`, an executable bit on `_PDCLIB_load_lc_messages.c`.) (a) Fix the two
    files and list them in `README-oocc.md`; (b) leave `libsrc/native816/pdclib` out of the style scripts.
    **Recommended: (a).**

## The owner's answers to questions 10-12 (2026-12-04)

> as recommended

10. `lib_common_strnlen` is left out under answer 7 with `lib_common_strlen`.
11. (a): ASCII's classification natively; `lib_common_ctype` is left out.
12. (a): the two files fixed and listed.

## Review round 1 (2026-12-04): the owner's dispositions

One fresh read-only reviewer; no critical or major findings. The owner: "as recommended".

| # | Finding | Disposition |
|---|---|---|
| F1 | `EXIT_FAILURE` -1 (status 255, run816's crash code); cc65's is 1 | fix: 1 |
| F2 | case-blind compares fold to lower case; cc65 folds to upper | fix: `toupper()` |
| F3 | `wchar_t` `unsigned int`, but cc65's `L"..."` is `char` | fix: `char`, and a test |
| F4 | `pdclib.sh` skips the printf drivers whole | fix: guard the 32-bit cases, run the drivers |
| F5 | `%lld` makes `vsnprintf` follow a null format pointer | fix: an invalid conversion |
| F6 | ASCII classification unchecked once `lib_common_ctype` is left out | fix: a native ctype test |
| F7 | 8 KB stack above the heap, undocumented | document |
| F8 | heap.c says block sizes are even | fix the comment |

Done (2026-12-04), each shown to fail with what it guards broken:
- F1, F2, F3, F5: `EXIT_FAILURE` 1; case-blind compares fold to upper case; `wchar_t` `char` (PDCLib's own
  assertion of it now compares with `L"x"[0]`, since cc65 gives `L'x'` `int`'s type); `%lld` is a bad
  conversion in `printf` (printed as it stands) and in `scanf` (the scan stops). `test/oocc/c/libchoices.c`
  checks all four, the `snprintf` terminator, and `%hhd` (PDCLib's own `%hhd` cases are for a signed `char`
  only, so nothing checked oocc's fix of it before).
- F4: `printf_testcases.h`'s cases written for a 32-bit `int` are under `#if INT_MAX > 32767`, the 16
  that depend only on `int`'s digit count with 16-bit expectations beside them, checked against C by hand;
  `_PDCLIB_print`, `sprintf`, `snprintf`, `vsnprintf` and `vsprintf` run again (PDCLib's tests: 120 pass). A
  broken `_PDCLIB_print_integer` fails all five. `printf`, `fprintf`, `vprintf` and `vfprintf` stay out: they
  print to a file (C1(e2)), and each one's `main()` is larger than a bank unoptimised (C3).
- F6: `test/oocc/c/ctype.c`, every class for 0 to 255 and EOF against ASCII's ranges. It found a PDCLib bug:
  `toupper(EOF)` and `tolower(EOF)` gave 0; fixed (README-oocc.md).
- F7: the 8 KB stack and its unguarded boundary with the heap, in `native.cfg` and `crt0.s`. F8: comment fixed.

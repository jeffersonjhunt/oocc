# OOCLib: oocc's C library

OOCLib is the C library of oocc's native 65816 toolchain, compiled by oocc itself (`cc65 -O`). It is the hosted
library in every native library `make lib` builds (`lib/oocc-medium.lib` and `oocc-large.lib` for run816,
`oo2-medium.lib` and `oo2-large.lib` for the OO-2, `oodos.lib` for OODOS 2.x programs) and string.h's part of the
freestanding `oocc-free-medium.lib` and `oocc-free-large.lib`. Its sources are here, in `libsrc/ooclib` (`functions/`, and `platform/oocc/`, the glue over
oocc's system layer); its headers are `include/`'s C headers and `include/ooclib/`. Its test drivers, one in each
source under `#ifdef TEST`, run natively by `test/oocc/ooclib.sh`.

## Origins

OOCLib began as **PDCLib**, the Public Domain C Library, https://github.com/DevSolar/pdclib, released under CC0
1.0 Universal (`COPYING.CC0` here; `licenses/PDCLib_LICENSE`), taken from its repository at **commit 38b588d
(2026-08-19)**. The commit that brought it in (dd35bf073, [plans/c1e-libc.md](https://github.com/jeffersonjhunt/oocc/blob/6aa14f156a88e272e8481886c4b91f67294f5316/plans/c1e-libc.md), the owner's answer 5) has it exactly
as published; `git log --follow` on any of its files shows every change since. Each file derived from PDCLib says
so in its header ("Derived from PDCLib (CC0) ...; part of OOCLib, oocc."), under PDCLib's own notice, which it
keeps; PDCLib's `Readme.txt`, `Notes.txt` and `Internals.txt` are its own documents. oocc takes nothing more from
PDCLib ([plans/clean-fork.md](https://github.com/jeffersonjhunt/oocc/blob/095fffe57958f3c05b60d977aff911e5ecd7b02e/plans/clean-fork.md), the owner's answer 7): stage CF takes what floating point needs by hand.

## Its changes since

- **The names** (the clean fork's unit 6, [plans/clean-fork.md](https://github.com/jeffersonjhunt/oocc/blob/095fffe57958f3c05b60d977aff911e5ecd7b02e/plans/clean-fork.md)): PDCLib's internal names `_PDCLIB_*` are
  `_OOCLIB_*` (identifiers, macros, include guards and files), `include/pdclib/` is `include/ooclib/`, its
  `functions/_PDCLIB/` is `functions/_OOCLIB/`, and the folder is `libsrc/ooclib` (`libsrc/pdclib` before).
- **What oocc doesn't build was removed** (unit 6), below.
- **The configuration**, oocc's switches, **the bugs fixed**, **the large data model**, **the lean start**,
  **cc65's choices** and **the platform**: the sections below. Each change in PDCLib's own files is marked `oocc` in
  a comment.

## The configuration

`include/ooclib/_OOCLIB_config.h` is oocc's, written after PDCLib's example platform's: `char` 8 bits
and unsigned (as cc65 has it), `short` and `int` 16, `long` 32, `long long` 64; data pointers 16 bits; `intmax_t`
is `long long` (oocc#216; `long` before); `va_list` walks the native convention's stacked argument slots
(spec/abi-65816.md, section 3); no threads. The 32-bit paths, `printf`'s and `scanf`'s conversions but `ll` and
`j`, `strtol`, `strtoul`, `atoi` and `atol`, compute in `_OOCLIB_xmax_t` and `_OOCLIB_uxmax_t`, `long` and
`unsigned long`, as they did when `intmax_t` was `long`; the 64-bit ones are modules of their own
(`_OOCLIB_print_ll`, `_OOCLIB_scan_ll`, reached through a hook their constructors set, and `_OOCLIB_strtox_ll`). A
file's offset (`fpos_t`'s, and `_OOCLIB_seek`'s) stays 32 bits (`_OOCLIB_FILE_OFFSET32`). It sets two switches of
oocc's own, which leave PDCLib's parts out rather than delete them:

| Switch | Why | What it leaves out |
|---|---|---|
| `_OOCLIB_NO_FLOAT` | no floating point until stage CF ([BRIEF.md](https://github.com/jeffersonjhunt/oocc/blob/7d6b536d21499b7aa7a32212ed7e109443cd38d5/BRIEF.md)) | `math.h`'s contents; `strtod` and its kin; `printf`'s `%f`, `%e`, `%g`, `%a`, which are taken as bad conversions |
| `_OOCLIB_NO_BIG_STRUCT_VALUE` | cc65 passed and returned a struct by value only up to 4 bytes (1.5 passes any) | `_OOCLIB_print_integer` takes the quotient and remainder separately (`ldiv`, once left out under it too, is built since oocc#210) |

`_OOCLIB_NO_LLONG`, a third, left out `long long` and the 64-bit types until oocc#216 brought them in.

cc65 defines `__OOCC__` (oocc's version); `_OOCLIB_internal.h` skips its `__STDC__` checks
under it, since cc65 is not a conforming compiler (no floating point).

## Not built, and removed

What PDCLib had that oocc doesn't build was removed in the clean fork's unit 6 ([plans/clean-fork.md](https://github.com/jeffersonjhunt/oocc/blob/095fffe57958f3c05b60d977aff911e5ecd7b02e/plans/clean-fork.md)), 68 files:
the floating-point ones (`functions/math`, `strtod` and its kin, the `bigint`, `fp` and `print_fp` helpers), the
`long long` ones (`atoll`, `llabs`, `lldiv`, `strtoll`, `strtoull`: oocc#216 wrote them again, and `imaxdiv`, by
hand from OOCLib's own 32-bit ones, `strtol.c` and the rest, not from PDCLib), the 8-byte-struct ones (`ldiv`,
`imaxdiv`: oocc#210 and oocc#216 wrote them again),
`_dlmalloc` (written for 32-bit and 64-bit machines: `libsrc/stdlib/heap.c` instead), PDCLib's time functions and
`_tzcode` (cc65's are used, in `libsrc/time`, so that `time_t` stays cc65's `unsigned long`), and `rand()`,
`srand()` and their seed (`libsrc/cc65/rand.c` gives cc65's sequence). Stage CF brings back what it needs. The
headers are unchanged by the removal but one: `_OOCLIB_tzcode.h`, tzcode's declarations, went too, with the block
of `_OOCLIB_stdinit.c` that included it (under `#ifndef __OOCC__`, so never compiled). `memcpy.c`, `memmove.c`, `memset.c` and `memcmp.c` aren't
built either, nor since oocc 1.9 `memchr.c`, `strchr.c`, `strrchr.c` and `strcpy.c` (the library has them in assembly, `libsrc/string`) but stay for their test drivers.

## Bugs fixed that show only where `int` is 16 bits or `char` is unsigned

- `_OOCLIB_scan.c`: `E_unsigned` was `1<<16`, which is 0 where `int` is 16 bits, so `scanf`'s unsigned
  conversions were read as signed. It is `(1L<<16)` now, as `_OOCLIB_print.h` writes its flags.
- `_OOCLIB_print.c`: `%hhd` converted through `char`, which is unsigned here; it converts through `signed char`.
- `ftell.c`: the buffered bytes were counted as `(int)bufend - (int)bufidx + ungetidx`, which is unsigned
  (`ungetidx` is a `size_t`), so a stream with unwritten bytes gave a position 65536 too small where `size_t` is
  16 bits and the offset 32: the sum wraps back only where they are the same width. It is counted in `long`.
  `fgetpos.c` had the same sum (a position 65533 off, so `fsetpos` then failed), and `fseek.c`'s `SEEK_CUR` too
  (harmless today, as a written stream is flushed first); both are counted in `long`.

## Bugs fixed

- `qsort()` and `qsort_s()` compared the sizes of their two parts, to stack the larger, as `ptrdiff_t`, which
  is 16 bits here: a part over 32,767 bytes compared as negative, so the smaller part was stacked and the larger
  sorted, and the stack of parts could overrun. They compare as `size_t` now, in both data models (oocc C4(c),
  review F1; the small library's `qsort` and `qsort_s` objects changed with it). Found by a 65,000-byte sort in
  the large model, which never finished; `test/oocc/c/qsortbig.c`.
- `fsetpos()` left an update stream (`"w+"`, `"r+"`) in the state its last call put it, so a read after a write
  and an `fsetpos()` gave EOF, and it left the end-of-file flag set; C (7.21.9.3) has it clear the flag, and a
  read or write may follow it. It does both now, as `fseek()` does. Found by `test/oocc/c/fileio.c`.
- `tmpnam()` used `tmpfile()`'s result without checking it, so where `tmpfile()` fails (a folder it can't write)
  it returned an empty name, not NULL. It returns NULL now.
- `toupper(EOF)` and `tolower(EOF)` gave 0: the C locale table's EOF entry holds its results as `unsigned char`.
  C (7.4.2) has them give EOF; they do now. Found by `test/oocc/c/ctype.c`.

- `_OOCLIB_prepread()` refused a stream with `_OOCLIB_FAPPEND`, so an `"a+"` stream could never be read: the first
  read after a write and a seek gave EOF and EBADF. C (7.21.5.3) lets `"a+"` be read anywhere and written at the
  end. The flag is out of the refusal now; `"a"` alone is still refused, as it has neither `_OOCLIB_FREAD` nor
  `_OOCLIB_FRW`. Every native library changes, in that one object only (oocc C6(a)). Found by C6(a)'s first
  program under OODOS; `test/oocc/c/fileio.c`.

- `vsnprintf()` (and so `snprintf()`) left the output unterminated when it was cut short in plain text after the
  last conversion: only `_OOCLIB_print()` put the null character at `s[n-1]`, so only a cut inside a conversion
  got one. C (7.21.6.5) wants it in either case.

- `strnlen_s()` was declared in `string.h` (Annex K) but defined nowhere, so a program that called it failed to
  link: PDCLib has no `functions/string/strnlen_s.c`, at oocc's import (38b588d) or at its master on 2026-12-07.
  oocc adds it, after C11 K.3.7.4.4: 0 for a null pointer, `maxsize` when there is no null character among the
  first `maxsize` characters, else the length. It has no runtime-constraints, so it reaches nothing outside
  itself, and it is in the freestanding library too ([plans/upstream-three.md](https://github.com/jeffersonjhunt/oocc/blob/7d6b536d21499b7aa7a32212ed7e109443cd38d5/plans/upstream-three.md)). Its driver and
  `test/oocc/c/strnlens.c` check it.

- `fflush()` of one stream wrote its buffer whatever the stream's last use: after a read it wrote what had been
  read ahead back to the file, at the system's position (or failed with `EBADF` on `stdin`). It flushes only a
  stream last written now, as `fflush(NULL)` already did. And a flushed update stream (`"w+"`, `"r+"`, `"a+"`)
  stayed marked as written, so the read C (7.21.5.3) allows after an `fflush()` gave EOF and `EBADF`; it may be
  read now, as after a seek. Found by `test/oodos/first.c`'s `buffer` run.
- `_OOCLIB_init_file_t()`, given `freopen()`'s stream and short of memory for its buffer, freed the stream, which
  `freopen()` then freed again. It leaves the stream to `freopen()` now.
- `fgets()` stopped after `size` characters, not `size - 1`, so a line longer than the array filled it and the null
  character went one byte past it. It reads at most `size - 1` now (C 7.21.7.2). PDCLib at oocc's import (38b588d)
  counts the same way. Found by `test/oodos/lean/getcmix.c` (oocc#21); `fgets.c`'s driver checks it.
- `_OOCLIB_prepread()` refused a stream with the end-of-file indicator set as an illegal one, so every read after the
  first `EOF` also set the error indicator and `errno` to `EBADF`. C (7.21.7.1) has such a read give `EOF` and
  leave the end-of-file indicator set, with no error; it does now. And `ungetc()` didn't clear the end-of-file
  indicator, as C (7.21.7.10) says it must, so the byte pushed back at the end of a file was never read: it does
  now. Found by `test/oodos/lean/getcmix.c` (oocc#21); `ungetc.c`'s driver checks both.

## Files fully buffered (for OODOS 2.7, the owner, 2026-12-11)

PDCLib's example platform can't tell a file from an interactive device, so `fopen()` and `freopen()` made every
stream line-buffered. oocc's systems can: a name opened is always a file (OODOS's `FS_OPEN` opens only files and
folders; its devices have calls of their own), so those streams are fully buffered now, as C (7.21.3) has a stream
that is known not to be interactive. Their buffer is `_OOCLIB_FILEBUFSIZ`, 2,048 bytes from the heap
(`_OOCLIB_config.h`), or `BUFSIZ` if that much can't be had. `BUFSIZ` stays 256: the standard streams' buffers are
static, and a program's `BUFSIZ` arrays are often on its stack. `stdin`, `stdout` and `stderr` are as they were:
line-buffered, and `stderr` unbuffered. Under OODOS each `FS_WRITE` costs about the same whatever its size, so a
program writing a line at a time made one a line: 200 lines took about 40 seconds on the emulated OO-2, and take
about 2 now (`test/oodos/first.c`'s `buffer` run checks the writes are few).

## The large data model (oocc C4(c), spec/abi-65816.md section 9)

OOCLib is compiled in both models (`lib/oocc-medium.lib` and `lib/oocc-large.lib`). Under
`__OOCC_LARGE__`, which cc65 defines for `--model large`, data pointers are 24 bits in 4 bytes, and three
things change; MEDIUM's code is as before:

- `_OOCLIB_config.h`: `intptr_t` and `uintptr_t` are `long` and `unsigned long` (PDCLib's static asserts want
  them as wide as a pointer), and `offsetof` converts through `unsigned long`, as cc65 warns of a 4-byte pointer
  converted to the 2-byte `size_t` (it is still a constant expression).
- `qsort.c` and `qsort_s.c`: the stack of pending partitions has 32 pointers, not 64. 64 four-byte pointers put
  the frame past the 255 bytes the native back end reaches from S, and 32 is enough where `size_t` is 16 bits:
  the larger part is the one stacked, so each level stacked at least halves what is left, and a part of 7
  elements or fewer isn't partitioned: at most about 14 levels of two pointers, under 65,536 bytes. That holds
  only with the fix below to the comparison that picks the larger part.

## The lean start ([plans/lean-start.md](https://github.com/jeffersonjhunt/oocc/blob/7d6b536d21499b7aa7a32212ed7e109443cd38d5/plans/lean-start.md))

A program pays only for what it uses. Two changes, in every native library (run816's, the OO-2's and OODOS's, both
models):

- **The streams are closed at exit through a hook.** `_Exit()` called `_OOCLIB_closeall()` itself, so every program
  linked `fclose()`, the stream buffers and, through `free()`, the heap. It calls `_OOCLIB_closeall_hook` now
  (declared in `_OOCLIB_internal.h`, defined in `_Exit.c`), a function pointer that is null until something opens or
  writes a stream: `_OOCLIB_prepwrite()` (every write: `fputc`, `fputs`, `fwrite`, `puts`, `vfprintf`), `fopen()`
  and `freopen()` set it to `_OOCLIB_closeall`; `tmpfile()` opens through `fopen()`. A program that never does
  links no stdio. The order at exit is C's, as before: the `atexit` functions, then the flush and close.
- **`_OOCLIB_stdinit.c` keeps only the standard streams.** The "C" locale's data it also held is in modules of its
  own, unchanged, in `platform/oocc/functions/_OOCLIB/`: `_OOCLIB_lc_ctype.c` (the `<ctype.h>` table),
  `_OOCLIB_lc_collate.c`, `_OOCLIB_lconv.c` (with `_OOCLIB_lc_numeric_monetary`), `_OOCLIB_lc_messages.c` (the
  `strerror()` messages) and `_OOCLIB_lc_time.c`. Each has a test driver, as `_OOCLIB_stdinit.c` has.

## A file tidied for the style check

The style checks (`ci/style`, doc/style.md) reject executable source files: `_OOCLIB_load_lc_messages.c` lost its
executable bit. It changes no code and carries no `oocc` comment, so it is listed here. (`_PDCLIB_bigint_from_pow10.c`
lost the trailing spaces in its table the same way; it went in unit 6.)

## cc65's choices, where C leaves one ([plans/c1e-libc.md](https://github.com/jeffersonjhunt/oocc/blob/6aa14f156a88e272e8481886c4b91f67294f5316/plans/c1e-libc.md), answer 6)

- `snprintf()` and `vsnprintf()` give -1 with `EOVERFLOW` for a size past `INT_MAX`, as POSIX has it, and
  `sprintf()` and `vsprintf()` give -1 with `EINVAL` for a null buffer; `sprintf()` and `vsprintf()` pass
  `INT_MAX` as their size.
- `raise()` (`platform/oocc`) ignores a signal left at `SIG_DFL`, as cc65's does, but for `SIGABRT`, which still
  ends the program, so `abort()` does as C says.
- cc65's functions beyond C are declared through PDCLib's extension hooks (`_OOCLIB_EXTEND_STRING_H` and its kin,
  set in `_OOCLIB_config.h`) in `include/oocc/`, so PDCLib's headers are unchanged; they are built
  from `libsrc/cc65/` and `stdlib/heap.c`.

## Beside cc65's headers

The native headers are OOCLib's (PDCLib's), with the few of cc65's that oocc keeps beside them in `include/`, so a program may
include both; `time.h` is always cc65's. For that:

- `NULL` is defined only where no cc65 header has defined it already.
- `stdbool.h`'s `bool` is the compiler's `_Bool` (oocc#176), C99's: a store into it gives 0 or 1. cc65's stdbool.h had `typedef unsigned char _Bool`.
- `assert.h` defines `static_assert` as cc65's does, as `_Static_assert`, except in C89 and C99 modes.

## The platform

`platform/oocc/` is oocc's platform glue, written after PDCLib's example platform. It calls only oocc's system
layer, `libsrc/sys/oocc_sys.h`, which is where the machine is: under run816, each call is a request
through run816's mailbox (`spec/run816-hostio.md`, C1(e2)), so files, stdin, stdout, stderr and the time are the
host's. `tmpfile()` makes a host file, `tmpNNNNN.ooc` in run816's working directory, removed when it is closed.

## Known limits

- `sprintf()` (and its kin) writing exactly 32,767 characters drops the last one, and writing 32,768 or more
  writes nothing. This is so in both data models and predates C4 (oocc C4(c) review); it is to be fixed later.

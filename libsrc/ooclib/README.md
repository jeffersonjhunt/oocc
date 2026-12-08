# PDCLib in oocc — an altered version

This is **an altered version of PDCLib**, the Public Domain C Library (CC0; see `COPYING.CC0`), taken from its
repository at commit 38b588d (2026-08-19). It is oocc's C library for the native 65816 back end
(`cc65`), compiled by oocc itself (plans/c1e-libc.md, the owner's answer 5). The commit that brought
it in has it exactly as published; `git log --follow` on any of its files shows every change since.
Each change in PDCLib's own files is marked `oocc` in a comment.

## The configuration

`include/pdclib/_PDCLIB_config.h` is oocc's, written after PDCLib's example platform's: `char` 8 bits
and unsigned (as cc65 has it), `short` and `int` 16, `long` 32; data pointers 16 bits; `intmax_t` is `long`;
`va_list` walks the native convention's stacked argument slots (spec/abi-65816.md, section 3); no threads. It
sets three switches of oocc's own, which leave PDCLib's parts out rather than delete them:

| Switch | Why | What it leaves out |
|---|---|---|
| `_PDCLIB_NO_LLONG` | cc65 has no `long long` | `long long` and the 64-bit types in the headers; `atoll`, `llabs`, `lldiv`, `strtoll`, `strtoull`; `printf`'s and `scanf`'s `ll` |
| `_PDCLIB_NO_FLOAT` | no floating point until stage CF (BRIEF.md) | `math.h`'s contents; `strtod` and its kin; `printf`'s `%f`, `%e`, `%g`, `%a`, which are taken as bad conversions |
| `_PDCLIB_NO_BIG_STRUCT_VALUE` | cc65 passes and returns a struct by value only up to 4 bytes | `ldiv`, `imaxdiv` (as cc65's own library leaves out `ldiv`); `_PDCLIB_print_integer` takes the quotient and remainder separately |

cc65 defines `__OOCC__` (oocc's version); `_PDCLIB_internal.h` skips its `__STDC__` checks
under it, since cc65 is not a conforming compiler (no `long long`, no floating point).

## Not built, and removed

What PDCLib has that oocc doesn't build was removed in the clean fork's unit 6 (plans/clean-fork.md), 68 files:
the floating-point ones (`functions/math`, `strtod` and its kin, the `bigint`, `fp` and `print_fp` helpers), the
`long long` ones (`atoll`, `llabs`, `lldiv`, `strtoll`, `strtoull`), the 8-byte-struct ones (`ldiv`, `imaxdiv`),
`_dlmalloc` (written for 32-bit and 64-bit machines: `libsrc/stdlib/heap.c` instead), PDCLib's time functions and
`_tzcode` (cc65's are used, in `libsrc/time`, so that `time_t` stays cc65's `unsigned long`), and `rand()`,
`srand()` and their seed (`libsrc/cc65/rand.c` gives cc65's sequence). Stage CF brings back what it needs. The
headers are unchanged by the removal. `memcpy.c`, `memmove.c`, `memset.c` and `memcmp.c` aren't
built either (the library has them in assembly, `libsrc/string`) but stay for their test drivers.

## Bugs fixed that show only where `int` is 16 bits or `char` is unsigned

- `_PDCLIB_scan.c`: `E_unsigned` was `1<<16`, which is 0 where `int` is 16 bits, so `scanf`'s unsigned
  conversions were read as signed. It is `(1L<<16)` now, as `_PDCLIB_print.h` writes its flags.
- `_PDCLIB_print.c`: `%hhd` converted through `char`, which is unsigned here; it converts through `signed char`.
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

- `_PDCLIB_prepread()` refused a stream with `_PDCLIB_FAPPEND`, so an `"a+"` stream could never be read: the first
  read after a write and a seek gave EOF and EBADF. C (7.21.5.3) lets `"a+"` be read anywhere and written at the
  end. The flag is out of the refusal now; `"a"` alone is still refused, as it has neither `_PDCLIB_FREAD` nor
  `_PDCLIB_FRW`. Every native library changes, in that one object only (oocc C6(a)). Found by C6(a)'s first
  program under OODOS; `test/oocc/c/fileio.c`.

- `vsnprintf()` (and so `snprintf()`) left the output unterminated when it was cut short in plain text after the
  last conversion: only `_PDCLIB_print()` put the null character at `s[n-1]`, so only a cut inside a conversion
  got one. C (7.21.6.5) wants it in either case.

- `strnlen_s()` was declared in `string.h` (Annex K) but defined nowhere, so a program that called it failed to
  link: PDCLib has no `functions/string/strnlen_s.c`, at oocc's import (38b588d) or at its master on 2026-12-07.
  oocc adds it, after C11 K.3.7.4.4: 0 for a null pointer, `maxsize` when there is no null character among the
  first `maxsize` characters, else the length. It has no runtime-constraints, so it reaches nothing outside
  itself, and it is in the freestanding library too (plans/upstream-three.md). Its driver and
  `test/oocc/c/strnlens.c` check it.

## The large data model (oocc C4(c), spec/abi-65816.md section 9)

PDCLib is compiled in both data models (`lib/oocc.lib` and `lib/oocc-large.lib`). Under
`__OOCC_LARGE__`, which cc65 defines for `--data-model large`, data pointers are 24 bits in 4 bytes, and three
things change; the small model's code is as before:

- `_PDCLIB_config.h`: `intptr_t` and `uintptr_t` are `long` and `unsigned long` (PDCLib's static asserts want
  them as wide as a pointer), and `offsetof` converts through `unsigned long`, as cc65 warns of a 4-byte pointer
  converted to the 2-byte `size_t` (it is still a constant expression).
- `qsort.c` and `qsort_s.c`: the stack of pending partitions has 32 pointers, not 64. 64 four-byte pointers put
  the frame past the 255 bytes the native back end reaches from S, and 32 is enough where `size_t` is 16 bits:
  the larger part is the one stacked, so each level stacked at least halves what is left, and a part of 7
  elements or fewer isn't partitioned: at most about 14 levels of two pointers, under 65,536 bytes. That holds
  only with the fix below to the comparison that picks the larger part.

## The lean start (plans/lean-start.md)

A program pays only for what it uses. Two changes, in every native library (run816's, the OO-2's and OODOS's, both
models):

- **The streams are closed at exit through a hook.** `_Exit()` called `_PDCLIB_closeall()` itself, so every program
  linked `fclose()`, the stream buffers and, through `free()`, the heap. It calls `_PDCLIB_closeall_hook` now
  (declared in `_PDCLIB_internal.h`, defined in `_Exit.c`), a function pointer that is null until something opens or
  writes a stream: `_PDCLIB_prepwrite()` (every write: `fputc`, `fputs`, `fwrite`, `puts`, `vfprintf`), `fopen()`
  and `freopen()` set it to `_PDCLIB_closeall`; `tmpfile()` opens through `fopen()`. A program that never does
  links no stdio. The order at exit is C's, as before: the `atexit` functions, then the flush and close.
- **`_PDCLIB_stdinit.c` keeps only the standard streams.** The "C" locale's data it also held is in modules of its
  own, unchanged, in `platform/oocc/functions/_PDCLIB/`: `_PDCLIB_lc_ctype.c` (the `<ctype.h>` table),
  `_PDCLIB_lc_collate.c`, `_PDCLIB_lconv.c` (with `_PDCLIB_lc_numeric_monetary`), `_PDCLIB_lc_messages.c` (the
  `strerror()` messages) and `_PDCLIB_lc_time.c`. Each has a test driver, as `_PDCLIB_stdinit.c` has.

## Two files tidied for cc65's style check

cc65's checks (`.github/checks`, the gate's first step) reject trailing spaces and executable source files:
`_PDCLIB_bigint_from_pow10.c` lost the trailing spaces in its table, and `_PDCLIB_load_lc_messages.c` its
executable bit. Neither changes any code; neither carries an `oocc` comment, so they are listed here.

## cc65's choices, where C leaves one (plans/c1e-libc.md, answer 6)

- `snprintf()` and `vsnprintf()` give -1 with `EOVERFLOW` for a size past `INT_MAX`, as POSIX has it, and
  `sprintf()` and `vsprintf()` give -1 with `EINVAL` for a null buffer; `sprintf()` and `vsprintf()` pass
  `INT_MAX` as their size.
- `raise()` (`platform/oocc`) ignores a signal left at `SIG_DFL`, as cc65's does, but for `SIGABRT`, which still
  ends the program, so `abort()` does as C says.
- cc65's functions beyond C are declared through PDCLib's extension hooks (`_PDCLIB_EXTEND_STRING_H` and its kin,
  set in `_PDCLIB_config.h`) in `include/oocc/`, so PDCLib's headers are unchanged; they are built
  from `libsrc/cc65/` and `stdlib/heap.c`.

## Beside cc65's headers

The native headers are PDCLib's, with the few of cc65's that oocc keeps beside them in `include/`, so a program may
include both; `time.h` is always cc65's. For that:

- `NULL` is defined only where no cc65 header has defined it already.
- `stdbool.h` gives `_Bool` as cc65's does (`typedef unsigned char _Bool`): cc65 has no `_Bool` type.
- `assert.h` defines `static_assert` as cc65's does, as `_Static_assert`, except in C89 and C99 modes.

## The platform

`platform/oocc/` is oocc's platform glue, written after PDCLib's example platform. It calls only oocc's system
layer, `libsrc/sys/oocc_sys.h`, which is where the machine is: under run816, each call is a request
through run816's mailbox (`spec/run816-hostio.md`, C1(e2)), so files, stdin, stdout, stderr and the time are the
host's. `tmpfile()` makes a host file, `tmpNNNNN.ooc` in run816's working directory, removed when it is closed.

## Known limits

- `sprintf()` (and its kin) writing exactly 32,767 characters drops the last one, and writing 32,768 or more
  writes nothing. This is so in both data models and predates C4 (oocc C4(c) review); it is to be fixed later.

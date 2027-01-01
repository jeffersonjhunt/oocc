# OOCLib and the libraries

OOCLib is oocc's C library, begun as PDCLib and compiled by oocc itself. `make lib` builds it into a library for
each platform and memory model, each with crt0, the runtime helpers and a system layer of its platform:

| Library | Model | For | Config |
|---|---|---|---|
| `oocc-medium.lib` (`oocc.lib` until 1.5) | MEDIUM | programs run by run816, the files and console the host's | `run816.cfg` |
| `oocc-large.lib` | LARGE | the same | `run816-large.cfg` |
| `oo2-medium.lib` (`oo2.lib` until 1.5) | MEDIUM | OO-2 images the ROM monitor calls | `oo2.cfg` |
| `oo2-large.lib` | LARGE | the same | `oo2-large.cfg` |
| `oodos.lib` | LARGE | OODOS 2.x programs (`cl65 -t oodos`) | `oodos.cfg` |
| `oocc-free-medium.lib` | MEDIUM | an image with no crt0: `string.h`'s functions, `<far.h>`'s `_f*` functions and the runtime helpers only | your own |
| `oocc-free-large.lib` | LARGE | the same | your own |

`make lib` also builds `muldiv.lib`, one for every target and model: `-muldiv`'s runtime helpers and start-up check,
linked before the target's library ([cc65](cc65.md#multiply-and-divide-on-the-northbridge--muldiv)).

The headers are in `include/`, found by cc65 without `-I`: C's standard headers, OOCLib's own in
`include/ooclib/`, the few of cc65's that oocc keeps (`cc65.h`, `conio.h`, `time.h` ...), the extras cc65 adds to
the standard headers (`include/oocc/`: `strdup`, `stricmp`, `strnlen`, `bzero`, `fileno` ...), and `<oodos.h>` for
OODOS's calls.

POSIX's calls: every library builds `close`, `unlink` and `fileno`, each a module of its own. `oodos.lib` builds the
rest of the file calls `<fcntl.h>` and `<unistd.h>` declare, `open`, `read`, `write`, `lseek`, `mkdir` and `rmdir`, on
the descriptors stdio's streams have (`read` and `write` give an `ssize_t`, 32 bits, `<sys/types.h>`'s), and `getcwd`, `chdir`, `isatty`, `access`, `getpid`, `stat`, `utime`,
`realpath`, `spawnv` and `spawnvp`, `getenv`, `setenv` and `unsetenv`: [doc/oodos.md](../oodos.md), "Files, the
console and the rest".

`long long` (1.14, oocc#216): `<stdint.h>`'s 64-bit types and `INT64_C`/`UINT64_C`, `<limits.h>`'s `LLONG_MIN`,
`LLONG_MAX` and `ULLONG_MAX`, `strtoll`, `strtoull`, `atoll`, `llabs` and `lldiv`, and `printf`'s and `scanf`'s `ll`.
`intmax_t` and `uintmax_t` are `long long` and `unsigned long long`, so `%jd`, `<inttypes.h>`'s `PRId64`, `SCNd64`
and the rest, `imaxabs`, `imaxdiv`, `strtoimax` and `strtoumax` are 64 bits. The 64-bit conversions are modules of
their own: a program links `printf`'s when it passes a `long long` to a variadic or unprototyped function, and
`scanf`'s when it passes a pointer to one ([cc65.md](cc65.md), "What a `long long` argument links"); without them
`printf` prints `%lld` as it stands, its 8 bytes consumed, and `scanf` stops there. `%d`, `%ld`, `strtol`, `atoi`
and `atol` compute in 32 bits, as before, and link no 64-bit code.

`div`, `ldiv` and `lldiv` (oocc#210) each return their struct by value, `ldiv_t` and `lldiv_t` by the hidden
address, and truncate toward zero, as C99 has it; each is a module of its own, linked only by a program that calls it.

What isn't there: floating point (`math.h` and `printf`'s `%f`, `%e` and `%g`, until stage CF).

The library's origins, its configuration, the bugs fixed, its choices where C leaves one, and its known limits are
in [libsrc/ooclib/README.md](../../libsrc/ooclib/README.md). What an OODOS program links, its files, console, heap and
command line, and the freestanding library are in [doc/oodos.md](../oodos.md).

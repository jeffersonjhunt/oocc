# The oocc user guide

oocc is the C toolchain for the OO-2 and OODOS 2.x: a C compiler, an assembler, a linker and their tools, for the
W65C816S in native mode, with its own C library. The tools keep cc65's names. Each one's `--version` says
`<tool> (oocc) <version> - Git <sha>`, or `- N/A` when built outside a git checkout.

## Start here

- [Getting started](../getting-started.md): building oocc, a first program for OODOS and for run816, the data
  models, where the libraries and configs are, and the environment variables.
- [C programs for OODOS 2.x](../oodos.md): `cl65 -t oodos`, `<oodos.h>`, what a program links, its stack, command
  line, files and heap, the OO-AP math card (`<ooap.h>`), sixel images (`<sixel.h>`), the freestanding library,
  ld65's `.816` format, and ca65 and ld65 as OODOS programs.

## The tools

| Page | What it covers |
|---|---|
| [cc65](cc65.md) | The C compiler: its options, predefined macros, pragmas, extensions, inline assembly and limits |
| [ca65](ca65.md) | The assembler: its options, the CPUs, syntax, expressions, symbols and scopes, every directive, macros |
| [ld65](ld65.md) | The linker: its options, link configs (memory areas, segments, the `bin` and `o816` formats), the configs oocc ships |
| [cl65](cl65.md) | Compile, assemble and link in one command |
| [ar65 and od65](ar65-od65.md) | Libraries of objects, and dumping an object file |
| [Profiling](profile.md) | Where a program's cycles and bytes go, by function and C line, and whether a change helped: `util/profile/ooprof.py` |

## The platform

| Page | What it covers |
|---|---|
| [The memory models and the calling convention](abi.md) | Sizes, the memory models (MEDIUM and LARGE), arguments and results, the direct page, assembly with C; a summary of [spec/abi-65816.md](../../spec/abi-65816.md) |
| [Threads](threads.md) | C11's `<threads.h>` on OODOS 2.17: each call, deadlines, the library's locks, and what is still one thread at a time |
| [OOCLib and the libraries](ooclib.md) | The libraries `make lib` builds, the headers, and [OOCLib's README](../../libsrc/ooclib/README.md) |
| [run816's host I/O](../../spec/run816-hostio.md) | How a program under run816 reaches the host's files and streams |

## What oocc is not

oocc is its own fork of cc65 (README.md, "Origins"). It compiles for the 65816 alone: cc65's 6502 code generator,
its 6502 targets and libraries, the other CPUs, the o65 and Atari formats, and the tools sim65, da65, grc65, sp65,
co65 and chrcvt65 are gone. ca65 and ld65 still assemble and link for the 6502, 65C02 and W65C02, in the `bin` format.
There is no floating point yet (stage CF). `long long` is 64 bits since 1.14, all its operators with it; its
library functions (`strtoll`, printf's `ll`) come with the library's next stage (oocc#123).

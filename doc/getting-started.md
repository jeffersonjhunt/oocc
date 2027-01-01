# Getting started with oocc

oocc is a C compiler, assembler and linker for the W65C816S in native mode: OODOS 2.x's programs, OO-2 images and
programs run by run816, oocc's 65816 test runner. This page builds it, compiles a first program for OODOS and for
run816, and says where the pieces are.

## Building

oocc builds on Linux (arm64 and x86-64) with a C compiler and GNU make:

```
make bin        # the tools, into bin/: cc65, ca65, ld65, cl65, ar65 and od65
make lib        # the libraries and their link configs, into lib/
```

The libraries are compiled by the tools, so `make lib` builds `bin` first if it must; `make -j8 bin lib` works in a
fresh tree. A built tree is used in place. The tools look for their headers, assembler includes, libraries and
configs beside their own `bin/` folder: `include/`, `asminc/`, `lib/` and `cfg/`.

To install, give the same `PREFIX` to the build and to the install. The tools have `PREFIX/share/oocc` compiled in:

```
make bin PREFIX=/usr/local
make lib
make install PREFIX=/usr/local
```

That puts the tools in `PREFIX/bin` and the rest in `PREFIX/share/oocc`: `include/`, `asminc/`, `lib/` and `cfg/`.

## Hello, OODOS

```c
#include <stdio.h>

int main(void)
{
    printf("Hello, world!\n");
    return 0;
}
```

```
cl65 -t oodos -O -o HELLO.816 hello.c
```

`-t oodos` compiles in the large data model, links `lib/oodos.lib` by `cfg/oodos.cfg` and writes the `.816` that
OODOS 2.x loads. Put it on an OOFS volume and run it from the shell. [oodos.md](oodos.md) covers OODOS programs in
full: `<oodos.h>`, what a program links, its stack and heap, and the freestanding library.

`cl65 -t oodos --bank-align` links by `cfg/oodos-bank.cfg` instead: every segment starts a bank, so the `.816` has
fewer relocations and loads faster, but each segment takes a bank's start. It is off by default
([oodos.md](oodos.md#bank-aligned-programs---bank-align)).

## Hello, run816

run816 runs a 65816 image on ooe-6502's 65816 core and gives the program's standard streams and files to the host.
oocc's own tests run on it. `ci/run816.sh` builds it against the ooe-6502 commit `util/run816/ooe-6502.pin` names
and prints its path:

```
RUN816=$(sh ci/run816.sh build-run816)
```

Compile, assemble and link with the library by its config, in one line, and run:

```
cl65 -O -C run816.cfg -o hello.bin hello.c oocc-medium.lib
$RUN816 hello.bin
```

The default target, `none`, has no config or library of its own, so the link names both; ld65 finds them by name.
The steps one by one:

```
cc65 -O hello.c -o hello.s
ca65 hello.s -o hello.o
ld65 -C run816.cfg -o hello.bin hello.o oocc-medium.lib
```

run816's exit code is the program's; a crash is 255 and a cycle limit (`-x`) 254.

The headers are found without `-I`. cc65 searches `include/` beside its `bin/`. `-I` adds a folder of your own
headers.

## The memory models

| | MEDIUM (the default; `--model medium`) | LARGE (`--model large`) |
|---|---|---|
| Data pointers | 16 bits; all data in bank 0 | 24 bits; static data in one data bank, the heap in any bank |
| Code | any bank; every call is `JSL` | the same |
| Predefines | `__OOCC_MEDIUM__` (1) | `__OOCC_LARGE__` (1) |
| run816's library and config | `oocc-medium.lib`, `run816.cfg` | `oocc-large.lib`, `run816-large.cfg` |
| The OO-2's (an image its ROM monitor calls) | `oo2-medium.lib`, `oo2.cfg` | `oo2-large.lib`, `oo2-large.cfg` |
| OODOS 2.x's | | `oodos.lib`, `oodos.cfg` (`cl65 -t oodos`), `oodos-bank.cfg` (`--bank-align`) |
| Freestanding (no crt0, system layer or heap) | `oocc-free-medium.lib`, with your own config | `oocc-free-large.lib`, with your own config |

A program is one model throughout: an object of the other model doesn't link. Hand-written assembly for LARGE is
assembled with `ca65 -D __OOCC_LARGE__=1`. LARGE, for run816:

```
cl65 -O --model large -C run816-large.cfg -o hello.bin hello.c oocc-large.lib
```

oocc 1.0's `--data-model small` and `large` were removed in 1.6 (cc65 and cl65 refuse them): use `--model medium`
and `--model large`. 1.0's `oocc.lib` is `oocc-medium.lib` from 1.5, and its `oo2.lib` `oo2-medium.lib`.

The calling convention, the memory layout and both models are in [spec/abi-65816.md](../spec/abi-65816.md).

## Where things are

| In the source tree | Installed, under `PREFIX` | What |
|---|---|---|
| `bin/` | `bin/` | the tools |
| `include/` | `share/oocc/include/` | the C headers: the C library's (OOCLib's, from PDCLib) and cc65's few |
| `asminc/` | `share/oocc/asminc/` | ca65's include files and macro packages (`oocc816.inc`, `longbranch.mac`) |
| `lib/` | `share/oocc/lib/` | the libraries (`oocc-medium.lib`, `oocc-large.lib`, `oocc-free-medium.lib`, `oocc-free-large.lib`, `oo2*.lib`, `oodos.lib`, and `-muldiv`'s `muldiv.lib`), and copies of their configs |
| `cfg/` | `share/oocc/cfg/` | the link configs (`run816*.cfg`, `oo2*.cfg`, `oodos*.cfg`), found by name by `ld65 -C` and `-t oodos` |
| `libsrc/` | | the libraries' sources; `make lib` builds them |

ld65 finds a library named without a path (`oocc-medium.lib`) in `lib/`, and a config named without a path in `cfg/`,
beside its `bin/` or installed.

## The environment

None of these is needed when the tools run from their tree or from their install. Each adds a folder that is
searched before the compiled-in one:

| Variable | Read by | Searched for |
|---|---|---|
| `OOCC_HOME` | cc65, ca65, ld65 | `include/`, `asminc/`, `lib/` and `cfg/` under it |
| `OOCC_INC` | cc65 | C headers |
| `OOCC_ASMINC` | ca65 | assembler include files |
| `OOCC_LIB` | ld65 | libraries |
| `OOCC_OBJ` | ld65 | object files |
| `OOCC_CFG` | ld65 | link configs |

cc65's own names (`CC65_HOME`, `CC65_INC`, `CA65_INC`, `LD65_LIB`, `LD65_OBJ`, `LD65_CFG`) are not read. Each tool's
search order is on its page of the guide: [cc65](guide/cc65.md#include-files), [ca65](guide/ca65.md#where-include-files-are-found)
and [ld65](guide/ld65.md#where-files-are-found).

## More

- [README.md](../README.md): what oocc is, its origins and how it is tested.
- [oodos.md](oodos.md): OODOS 2.x programs.
- [spec/abi-65816.md](../spec/abi-65816.md): the calling convention and the data models.
- [spec/run816-hostio.md](../spec/run816-hostio.md): run816's host input and output.
- [The user guide](guide/README.md): every tool's options, the configs, the libraries.

# The memory models and the calling convention

The contract between compiled C, the runtime, crt0 and hand-written assembly is
[spec/abi-65816.md](../../spec/abi-65816.md). This page sums it up; the spec is the reference.

## The machine at every call

Native mode, with A, X and Y 16 bits (M and X clear) and the decimal flag clear, at every call and return. A
function keeps D, DBR and S as it was called with them, and puts back the direct page's callee-saved registers. A, X,
Y and the C, Z, N and V flags are scratch; the I flag is left as the caller had it.

## Sizes

| Type | Bytes |
|---|---|
| `char` (unsigned by default) | 1 |
| `short`, `int` | 2 |
| `long` | 4 |
| a function pointer | 4 (24 bits used) |
| a data pointer | 2 in MEDIUM, 4 (24 bits used) in LARGE |
| `size_t`, `ptrdiff_t` | 2 |

Little-endian; no alignment: any object may be at any address. No `long long`, `float` or `double`.

## The memory models

Two of the ABI's three models are built: MEDIUM and LARGE (SMALL, spec section 9.11, isn't yet). `--model` chooses
one ([cc65](cc65.md)); oocc 1.0's `--data-model small` and `large`, deprecated, are MEDIUM and LARGE.

| | MEDIUM (`--model medium`, the default) | LARGE (`--model large`; `-t oodos`'s) |
|---|---|---|
| Data pointers | 16 bits | 24 bits, in 4 bytes |
| Static data (`RODATA`, `DATA`, `BSS`) | bank 0 | one data bank of the program's own, at most 65,535 bytes |
| DBR | 0 | the data bank |
| The heap | bank 0 | any bank |
| The stack and the direct page | bank 0 | bank 0 |
| Code | any bank from 1 up | the same |
| Predefines | `__OOCC_MEDIUM__` (1) | `__OOCC_LARGE__` (1) |
| Its objects import (its marker) | `__oocc_model_medium` | `__oocc_model_large` |

Code is in any bank: every call is `JSL` to a 24-bit address and every return `RTL`. A function lies within one bank;
a file's functions are split between banks by `--code-bank-limit` ([cc65](cc65.md)).

In LARGE no C object crosses a bank or includes a bank's last byte. A pointer stepped past its bank's end
wraps to the bank's start (spec section 9.5): walk an object, never from one bank into the next.

A program is one model throughout. Each object imports its model's marker, which only its model's crt0 and libraries
(or the freestanding library) export, so objects of the two models don't link together. MEDIUM's crt0 also exports
`__oocc_model_small`, the marker oocc 1.0's small-model objects import, so they still link into MEDIUM programs; they
don't link into LARGE ones. Hand-written assembly for LARGE is assembled with `ca65 -D __OOCC_LARGE__=1`.

## Arguments and results

- The **first argument** is in A when the function has a prototype without `...`: a 2-byte one in A, a 4-byte one in
  A (the low word) and X (the high word).
- **The rest are on the stack**, pushed right to left, so the second argument is at `4,s` after the `JSL`, above the
  3-byte return address. The caller removes them.
- **A variadic function** takes every argument on the stack, the first one too.
- Each argument takes 2 bytes, or 4 for a `long`, a function pointer, a large-model data pointer or a 4-byte struct.
  A `char` is widened to 16 bits.
- **Results**: 1 and 2 bytes in A; 4 bytes in A (low word) and X (high word).
- `__fastcall__` and `__cdecl__` mean the same.

## The direct page

Each context (a program, an interrupt handler, OODOS's kernel) has its own direct page, and compiled code reaches its
registers only through D, never at a fixed address. It gives the compiler 64 bytes at D:

| Offset | Name | Across a call |
|---|---|---|
| `$00`-`$0F` | `r0`-`r3`, 4 bytes each | scratch |
| `$10`-`$1F` | `r4`-`r7` | kept: code that changes one puts it back |
| `$20`-`$3F` | | reserved: nothing may use them |

`asminc/oocc816.inc` names them for assembly (`.include "oocc816.inc"`).

## The stack and the frame

The hardware stack, in bank 0, holds the arguments and the locals, reached by stack-relative addressing (`lda 3,s`);
there is no frame pointer. Stack-relative addressing reaches 255 bytes, so a local more than 255 bytes from S is
refused at compile time.

A call through a pointer goes by the runtime's `__callr0`, with the target in `r0`, so it works with any D.

## Assembly and C

- A C name `foo` is the assembly symbol `_foo`. Call it from ca65 with `jsl f:_foo`.
- **Assembly called from C** takes its first argument in A (and X), the rest from `4,s`, returns its result in A (and
  X), keeps D, DBR, S and `r4`-`r7`, and returns by `RTL` with M and X clear and the decimal flag clear.
- **Assembly calling C** is in native mode with `REP #$30` and the decimal flag clear, has D at a 64-byte direct
  page of its own and DBR the C code's (0, or the data bank in the large model), pushes the arguments after the first
  right to left, loads the first into A (and X), `JSL`s, and pops what it pushed.
- **An interrupt handler in C** is entered through an assembly stub that saves the registers, sets D to the handler's
  own direct page and DBR to the C code's, and calls it by `JSL` (spec section 8).

For OODOS's system calls, see `<oodos.h>` in [doc/oodos.md](../oodos.md).

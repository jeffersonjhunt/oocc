# C1(d): function pointers and `switch` — plan

Unit C1(d) of plans/c1-codegen.md: 3-byte function pointers (24 bits stored in 4 bytes, spec/abi-65816.md decision
2), indirect calls that work with **any D** (S1's `JMP [abs]` lesson; spec section 7's `__callr0`), and `switch`.

**Done when** (plans/c1-codegen.md): tests call through pointers from two contexts with different D. Plus
`test/oocc/c` tests for each part, `cc65150311` (a function's address) joins the native `test/val` list, and
everything C1(a)-(c) runs keeps passing. Tier `undeployed`, class `behaviour`: one gate at the end on arm64 and
x86-64, one review round.

## What was found before planning (2026-12-04)

- **cc65 has one pointer size.** `SizeOf` gives every `T_PTR` `SIZEOF_PTR` (2), and the code generator's type for
  any pointer is `CF_PTR` (16-bit unsigned). A 4-byte function pointer means the front end must tell a pointer to
  a function from a data pointer: its size, its code-generator type (natively `CF_LONG | CF_UNSIGNED`, so it
  loads, stores, pushes, compares and returns as a `long` does), and its static initialisers (`initdata.c`).
- **A function's address** is loaded today with `lda #label`, which ld65 stops with a range error for code in
  bank 1 (C1(b) made it so on purpose). It becomes A = `.loword(label)`, X = `^label`.
- **Calls through a pointer** stop with "can't compile yet" in `FunctionCall`. cc65 evaluates the pointer first,
  keeps it on the stack when there are arguments, then the arguments, then calls `g_callind`.
- **`switch`** stops in `g_switch`. cc65 builds its cases as a tree compared a byte at a time (6502 code); natively
  a chain of 16-bit (or 32-bit) compares does the same job.
- **`__callr0`** exists only by hand in `test/oocc/abi/calls.s`; the runtime (`rt816.s`) needs it.
- Not C1(d)'s, as decided in C1(b): wrapped calls (`trampoline`) and computed goto (`computedgoto`) stay 6502-only.

## The work

| Part | What | Tested by |
|---|---|---|
| 1. The type | a pointer to a function is 4 bytes natively (`SizeOf`), its code-generator type a 32-bit unsigned (`CG_TypeOf`); static initialisers emit the 24-bit address and a zero byte; casts as question 1 says | `sizeof` of function pointers, arrays and structs of them; initialised tables of them; `==`, `!=` and against 0 |
| 2. Addresses | a function's address as a value: A = low 16 bits, X = the bank | taking addresses of functions in bank 1, comparing them |
| 3. Indirect calls | `__callr0` in `rt816.s`; `g_callind`: the pointer kept in its stack slot while the arguments are evaluated, then copied to `r0`, the first argument pulled into A (and X), `JSL __callr0`, the arguments and the slot dropped | calls through locals, globals, struct members and array elements; with 0, 1, 2 and 4-byte first arguments and stacked ones; a pointer returned by a call and called |
| 4. Any D | the done condition: a test entry in crt0 (question 2) calls a C function with D moved elsewhere; that function calls through a pointer | the same calls from two contexts whose D differs |
| 5. `switch` | `g_switch` natively: a compare chain over the case values, `char`, `int` and `long`, then the default | cases at the edges (0, -1, `0x7FFF`, `0x8000`, `0x10000` for `long`), fall-through, default first and last, a sparse and a dense set |
| 6. `test/val` | `cc65150311` joins `test/oocc/val.sh` | the list |

Each part is committed when its tests pass.

## Risks

- **The front end's single pointer size.** Code that asks "is this a pointer" and then assumes 2 bytes (pointer
  arithmetic, `?:`, comparisons, conversions to `bool`) can treat a function pointer as 16 bits. Each part's tests
  use function pointers in those positions; the review is asked to hunt for the rest.
- **`r0` overwritten before the call.** Spec section 7: evaluating the first argument mustn't overwrite `r0`.
  Keeping the pointer on the stack until after the arguments, and copying it to `r0` last, avoids it.

## Questions for the owner (2026-12-04)

1. **Casts between function pointers and data pointers.** A function's 24-bit address doesn't fit a 16-bit data
   pointer, and a data address in bank 0 isn't code. C leaves such casts undefined; cc65 allows them silently.
   Options: (a) an error natively, for a cast either way between a function pointer and a data pointer (`void *`
   included); casts to and from `long` keep all 24 bits; (b) allow them, silently truncating to 16 bits as cc65
   does today; (c) allow them with a warning. **Recommended: (a).** A truncated function pointer calls into the
   wrong bank, a bug found only at run time; an error finds it at compile time. If C1(e)'s library needs to carry a
   function pointer through `void *`, it gets a `long` or a union instead.
2. **How the "any D" test moves D.** A test-only entry in `test/oocc/run816/crt0.s`, `oocc_call_with_d`, sets D
   to a value given, calls a C function through `__callr0` with one argument, and puts D back; a C test calls
   the same function through it with two values of D and directly. **Recommended: yes**, beside `oocc_restart`,
   test support that stays out of the C library.

The answers are recorded verbatim below before code.

## The owner's answers (2026-12-04)

> as recommended

1. (a): a cast either way between a function pointer and a data pointer (`void *` included) is an error natively;
   casts to and from `long` keep all 24 bits.
2. `oocc_call_with_d` goes into `test/oocc/run816/crt0.s` as test support, beside `oocc_restart`.

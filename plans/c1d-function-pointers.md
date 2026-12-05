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

## Progress (2026-12-04)

Parts 1-6 are built:
- **The type:** natively `SizeOf` gives a pointer to a function 4 bytes and `CG_TypeOf` a 32-bit unsigned; an
  address loads at its type's size (`loadexpr.c`), so a function's address is A = low 16, X = the bank; static
  initialisers pass the type down and emit `.faraddr` and a zero byte (`initdata.c`, `g_defdata`).
- **Casts (answer 1):** `typeconv.c` refuses a function pointer to or from a data pointer, explicit or implicit,
  except a null pointer constant; a `long` holds one whole.
- **Calls through a pointer:** `FunctionArgList816` leaves the first argument stacked for a pointer call;
  `FunctionCall` then loads the pointer into `r0`, pulls the first argument, and calls `__callr0` (now in
  `rt816.s`). A pointer that is an expression is kept on the stack (4 bytes) while the arguments are evaluated.
- **Any D (answer 2):** `oocc_call_with_d` and `oocc_get_d` in crt0.s; `anyd.c` runs a function that calls through
  a pointer with D at crt0's place, at `$D000` and at `$D123`.
- **switch:** a compare chain over the case values (a `char` masked to its byte; a `long` comparing A then X).
- **`test/val`:** `cc65150311` joins the list (29 programs).

Tests: `fnptr.c`, `anyd.c`, `switch.c`, and `err/fpcast.c`, which run.sh requires to fail on exactly its marked
lines. Shown to fail with the thing they guard broken: `__callr0` reading `r0` from a fixed address, as vbcc's
`JMP [abs]` did in S1 (only `anyd.c` fails: exit 254); a `char` switch not masked; a `long` switch ignoring the
high word; the cast check off. `switch.c` gives 42 on the 6502 too.

Found on the way: crt0.s used `r0` before defining it, so ca65 assembled `sta r0` as absolute `$0000`, not
direct page; `anyd.c` caught it. `r0` is now defined first.

## Review round 1 (2026-12-04)

A fresh read-only reviewer, on 9072fc78b. It compiled and ran each case natively and with upstream's 6502 back end
(sim65); it found nothing wrong in the calls, static and local data, `switch`, `__callr0` and `oocc_call_with_d`,
and the 6502 output unchanged (323 programs compared). The owner's dispositions:

> as recommended

| # | Kind | Finding | Disposition |
|---|---|---|---|
| F1 | major · real | `c ? fp : 0` set only A in the `0` branch; X, the bank, kept what was there, so the null pointer could be non-null | fixed: natively the null branch beside a function pointer is widened (`hieQuest`); `fnptr.c` 15-18, after a `long` compare leaves X = 5 |
| F2 | minor · real | `fp = c ? g : NULL` was refused natively: the `void *` rule came before the null-pointer one (C11 6.5.15p6 has it the other way) | fixed: natively a null pointer constant beside a function pointer gives the function pointer's type; `fnptr.c` 17-18, `err/fpcast.c` |
| F3 | minor · guard | `c ? f : v` truncated to 16 bits silently, and `fp == v` got no diagnostic: both missed answer 1's rule | fixed: the same error natively in `?:` and in comparisons; two more lines in `err/fpcast.c` |
| F4 | minor · real | fastcall is the default, so every call through a pointer with parameters copied the pointer to the stack | fixed: natively a pointer variable (global, static, local, an element of one) is loaded after the arguments, from where it lives (C leaves the order unspecified); only an expression is kept on the stack. `fnptr.c` 19-20 |
| F5 | nit · contrived | a branch in `g_defdata` for a char-sized address was unreachable | fixed: removed |
| F6 | nit · contrived | `} else` / comment / `if (IsFuncPtr)` in `FunctionCall` | fixed: `} else if (IsFuncPtr) {` |

Each fix undone fails its test: F1 `fnptr` 15; the `?:` rule off, `fnptr` (it no longer compiles) and
`err/fpcast.c`; the comparison check off, `err/fpcast.c`. F4 only makes the code smaller, so undoing it passes;
`fnptr.c` 19-20 cover its new path. The 6502 output is unchanged for 319 programs (`test/val` and `switch.c`).

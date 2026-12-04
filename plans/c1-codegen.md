# C1: the 65816 code generator — plan

Stage C1 of BRIEF.md: the 65816 code generator for v1's model (native mode, 16-bit A and index, `int` 16, `long` 32,
`JSL`/`RTL` across banks, 3-byte function pointers, the hardware stack with stack-relative addressing,
pseudo-registers on the direct page through D). The owner's intake answers (plans/c0-fork-setup.md) split it into
five units, with the calling convention reviewed as an interface before any code.

**Done when** (BRIEF): cc65's `test/val` and `test/ref` pass for the 65816, run by run816, beside the 6502 runs that
keep passing, plus the regression tests for what S1 found in other compilers.

This lifecycle is **C1(a)**: tier `undeployed`, class `interface` (the convention is what OODOS's C, its assembly
shims and every later stage build against). So **this plan is reviewed before code**, and the convention document
is the unit's first deliverable, reviewed by the owner before the back end is written to it.

## What was found before planning (2026-12-04)

- **The data model against OODOS's D2.** oodos `hw/future/oodos2.md` D2 says OOFS needs 24-bit data pointers ("A
  small data model (bank 0 only) can't hold them"): OODOS's kernel calls OOFS with buffers that belong to programs
  in any bank. BRIEF's v1 keeps data pointers at 16 bits within the data bank, with far data in C4. **C2's trial
  still fits v1.** S1's `trial.c` has about 14 KB of static data (the 5.6 KB context and the node buffers), which is
  one bank. Only its harness's RAM-disk driver (`main816.c`, `rd_read`/`rd_write` at `$100000`) reads far memory,
  and a small far-copy helper in assembly can do that. **OODOS proper does not fit v1:** oocc can't meet D2's
  requirement, and so can't replace vbcc for OODOS, until C4. See question 1.
- **The C library.** `test/val` and `test/ref` (318 and 61 programs) call `printf` 2,442 times, plus `fprintf`,
  `sprintf`/`snprintf`/`vsprintf`, `memcpy`/`memset`/`memcmp`, `strlen`/`strcmp`/`strcpy`, `malloc`/`free`,
  `assert`, `setjmp`/`longjmp`, `atoi`, `strtol`, `rand`, `time`, `exit` and `fopen`. cc65's library is 6502
  assembly (`libsrc/common`: 157 `.s`, 30 `.c`), and none of it runs in native mode with 16-bit registers. So C1's
  done condition needs a C library, which BRIEF places in C2. See question 2.
- **The front end needs little.** `int` is 16 bits and `long` 32 already (`datatype.h`). `SIZEOF_PTR` is the one
  pointer size and has 3 uses, so 3-byte function pointers mean splitting function pointers out of it through the
  type code.
- **The optimiser** (`codeopt.c` and 40 `copt*`/`codeopt*` files) works on 6502 code with 8-bit A, X and Y.
  Retargeting it is C3. See question 4.
- **No upstream C test uses `--cpu 65816`**, and upstream's `--cpu 65816` today means 6502 code with 65816
  opcodes, run in emulation mode. See question 3.
- **C0's carried findings:** F1 (run816 needs host file I/O, and stderr apart from stdout, before C1(e)) and F9
  (crt0 copies initialised data into bank 0).

## Units

| Unit | What | Done when |
|---|---|---|
| **C1(a)** | **The convention** (`spec/abi-65816.md`): reviewed by the owner first. Then the back end's skeleton: selection (question 3), a code generator of its own beside the 6502's (`src/cc65/codegen816.c`, reached from each `g_*` function in `codegen.c` when the native back end is selected; see question 5), function entry and exit, `JSL`/`RTL`, arguments and locals by stack-relative addressing, return values, a minimal run816 crt0 | `int main(void) { return 42; }` and a call with arguments compile, assemble, link, and exit with the right code in run816. The stack measurement (intake answer 3) recorded |
| C1(b) | 16-bit expressions: `char`/`int`/pointer arithmetic, compares, branches, loops, globals and statics, arrays, structs | the `test/val` programs that use only these pass |
| C1(c) | 32-bit `long` and the runtime helpers (multiply, divide, modulo, shifts, compares) | S1's regressions pass: 32-bit `~` and negation, masking a 32-bit value to a byte, unsigned compares at and above `0x80000000`, the `int`/`uint16_t` loop |
| C1(d) | 3-byte function pointers and indirect calls that work with **any D** (S1's `JMP [abs]` lesson); `switch` | tests that call through pointers from two contexts with different D |
| C1(e) | `test/val` and `test/ref` whole: the C library (question 2), run816's host I/O (C0's F1), the 6502 runs unchanged | BRIEF's C1 done condition |

Each unit is a lifecycle of its own, on its own branch, gated and reviewed, merged on the owner's word.

## C1(a) in detail

1. **`spec/abi-65816.md`, the convention**, written before the back end:
   - The machine state at every call boundary: native mode, M = X = 0 (16-bit A and index), decimal clear. What a
     function must keep (D, the data bank, S balanced, the direct page's callee-saved part) and what it may change
     (A, X, Y, the flags, the scratch pseudo-registers).
   - Arguments: pushed on the hardware stack, right to left, so `printf`'s first argument is at a fixed offset.
     Whether the caller or the callee removes them (the caller, recommended, so variadic and fixed-argument calls
     are alike), and whether the last argument comes in a register (cc65's `fastcall`: decide by the measurement).
     `char` arguments promoted to 16 bits.
   - The frame: after `JSL` the return address is at 1-3,s, the arguments above it. Locals are made by moving S
     (`TSC`/`SEC`/`SBC #n`/`TCS`, or `PHA`s for a few bytes), so every local and argument is at a constant offset
     from S that the code generator tracks as it pushes and pops.
   - Return values: 8 and 16 bits in A; 32 bits in A (low) and X (high); a 3-byte function pointer in A (low 16)
     and X's low byte (bank); a struct by a hidden pointer argument.
   - The direct page: the compiler's pseudo-registers at fixed offsets from D (scratch, a 32-bit accumulator's high
     word as cc65's `sreg`, pointer temporaries), size stated. Every access goes through D; nothing assumes D = 0,
     and no fixed bank 0 address is used, so a program, a driver and OODOS's kernel each have their own direct page
     (oodos2 D2, "the direct page and the stack are per context").
   - Indirect calls (written in (a), built in (d)): the target is pushed as a return address and reached by `RTL`,
     or by `JML [dp]` through the caller's own direct page, never through a bank 0 absolute.
   - Far data pointers (C4) are reserved: their size (3 bytes used, stored in 4) and how they are passed (A and X,
     as a `long`), so C4 adds a type and changes no existing call.
   - Interrupts: the convention a C interrupt handler would need (its own D and data bank), stated only, not built.
   - What OODOS's assembly needs to call C and be called by it: the shim's shape, against D1 (`JSL OS_CALL`, the
     function in X, carry on error) and D2.
2. **The owner reviews the convention** as an interface: one round on the document, against BRIEF, D1, D2, D3 and
   S1's findings.
3. **The measurement (intake answer 3):** the same small functions hand-compiled both ways, the hardware stack with
   stack-relative addressing and cc65's direct-page software stack, compared in bytes and cycles in run816. If the
   hardware stack doesn't win, the convention goes back to the owner before code.
4. **The skeleton**, to the convention: selection (question 3), `codegen816.c`, entry and exit, calls, arguments,
   locals, returns, `return 42`, a crt0 for run816 (D and S set, data bank set, initialised data copied into bank 0
   per C0's F9, `main` called, its result returned to run816).
5. **Tests:** small C programs under `test/oocc/` (new), each built for the 65816 and run in run816 by a target in
   `ci/check.sh`, with the 6502 suite still passing.

## Risks

- The `g_*` interface may carry 6502 assumptions (A/X as the primary register pair, `sreg`, a byte-addressed
  zero-page stack, `ptr1`), which a 16-bit machine may not fit one for one. If it doesn't fit, C1(b) is larger than
  planned. Found out in (a)'s skeleton, and reported then.
- The stack offsets the code generator tracks drift whenever it pushes or pops without accounting for it. Every
  test in (a) and (b) checks that S on return equals S on entry.
- Two code generators in one compiler: everything that calls `g_*` must be right for both. The 6502 suite on every
  gate guards the 6502 side.

## Questions for the owner (2026-12-04)

1. **The data model.** BRIEF's v1 (16-bit data pointers, one bank) runs C2's trial with a far-copy helper in its
   harness, but OODOS's D2 needs 24-bit data pointers, so oocc can't take over from vbcc until C4. Options:
   (a) keep v1 as BRIEF has it, with the convention reserving far pointers now so C4 adds without changing calls;
   (b) make v1 large data (every data pointer 24-bit, an object never crossing a bank), which is what D2 asks for
   but makes every pointer access long-indexed and larger and slower;
   (c) v1 small data with a `far` qualifier from the start (part of C4 brought forward).
   **Recommended: (a).** Correctness first on the simpler model; far pointers designed now, built in C4; the
   reopening of D2 after C2 is told that C4 is needed too.
2. **The C library for C1(e).** The suite needs `printf` and friends, `malloc`, `setjmp` and more, and cc65's
   library is 6502 assembly. **Recommended:** a small C library written in C and compiled by oocc itself (with
   `setjmp`, the runtime helpers and the I/O stubs in assembly), scoped to what the suite uses. It grows into C2's
   libc for OODOS. This moves part of C2 into C1(e), and compiling it is a test of the compiler in itself.
3. **How the native back end is selected.** Upstream's `--cpu 65816` means 6502 code with 65816 opcodes, in
   emulation mode. Options: (a) `--cpu 65816` selects the new native back end in this fork; (b) a new option (e.g.
   `--native816`, implied by the `oo2` target) selects it, and `--cpu 65816` keeps upstream's meaning.
   **Recommended: (b).** Upstream's meaning stays, so merges and an offer upstream after C2 stay clean.
4. **The optimiser in C1.** cc65's optimiser assumes 8-bit registers. **Recommended:** off for the native back end
   until C3, which writes 65816 passes. `-O` is accepted and ignored for it, with a note. C1 is correct and large;
   C3 makes it small.

The answers are recorded verbatim below, before the convention is written.

## The owner's answers (2026-12-04)

> as recommended

So:

1. **(a)**: v1 as BRIEF has it (16-bit data pointers in one bank). The convention reserves far data pointers now,
   so C4 adds them without changing any call. D2 is reopened after C2, told that C4 is needed too.
2. **Yes**: C1(e)'s library is a small C library written in C and compiled by oocc (with `setjmp`, the runtime
   helpers and the I/O stubs in assembly), scoped to what the suite uses, growing into C2's libc.
3. **(b)**: a new option (e.g. `--native816`, implied by the `oo2` target) selects the native back end;
   `--cpu 65816` keeps upstream's meaning.
4. **Yes**: the optimiser is off for the native back end until C3; `-O` is accepted and ignored for it, with a note.

## The convention's review (2026-12-04)

`spec/abi-65816.md` was put to the owner with four decisions (data in bank 0 with DBR 0; function pointers stored
in 4 bytes; every argument on the stack; 64 bytes of direct page laid out 16/16/32). The owner asked two questions
first:

> but the 16 bit pointers are only temporary or will atleast have the otion of being 24 pointers at some point?

> does it have to be far pointers?

The answers given: 16-bit data pointers are v1's only; C4 brings 24-bit ones, and section 9 already fixes how they
are passed. Four ways to reach other banks were laid out: (A) a large data model, every data pointer 24-bit, plain
C; (B) a `far` qualifier; (C) no 24-bit pointers in C, copies at the edges (which would change D2's requirement);
(D) a data bank of the program's own with a second stack for address-taken locals. Recommended for C4: (A), with
(B) possibly later as a speed option; the choice made at C4, after C2's numbers. None of them changes C1. The
owner's answer:

> as recommended

So the four decisions stand as recommended, and C4 is to plan on (A), the large data model.

## The stack measurement (C1(a) step 3, 2026-12-04)

`test/oocc/measure/stack.s`, run by `measure.sh` in run816 (ooe-6502 76a750d8): three functions hand-compiled as a
non-optimising generator would, in three styles. HW is the agreed convention; SW is cc65's software stack carried
to 16 bits at its best (pushes inline, not through its `pushax` helper); REG is HW with the first argument in A.
Every build gave the right result. Cycles are whole runs (the same setup loop in each); bytes are each function's.

| | HW | SW | REG |
|---|---|---|---|
| `y = add(i, 40)` ×1000, cycles | 77,073 | 122,073 (+58%) | 63,073 (−18%) |
| `sum(arr, 100)` ×10, cycles | 59,243 | 95,713 (+62%) | (as HW: the argument is spilled anyway) |
| `fib(15)`, cycles | 100,700 | 172,704 (+72%) | 77,022 (−24%) |
| bytes: `add`, `sum`, `fib` | 6, 51, 35 | 19, 77, 64 | 4, 51, 29 |
| bytes: one call of `add` (two arguments, popped) | 14 | 22 | 12 |

**The hardware stack wins** by about 60-70% in cycles and 40-70% in bytes against cc65's model at its best, so
the convention stands on intake answer 3. **The first argument in A** saves a further 18-24% of cycles on
call-heavy code and a few bytes a function, more than the convention's decision 3 assumed ("a push and a pull a
call"); this went back to the owner.

The owner's answer on the register argument (2026-12-04):

> Go with b

So decision 3 is now (b): the first argument in A (A and X for 4 bytes) except for variadic functions, and calls
through a pointer by `__callr0`, which reads the target through D from `r0`. `spec/abi-65816.md` is changed to
match. `test/oocc/abi/calls.s` runs the direct call and `__callr0` (to bank 2, and to `$030000` with a 32-bit first
argument) in run816 with D = $1234: exit 42, D and S kept; without `__callr0`'s `DEC A` it exits 1.

## Found starting the skeleton (2026-12-04): cc65's code buffer only knows the 6502

The plan's first risk was that the `g_*` interface might not fit a 16-bit machine. A bigger one is under it: every
line of code that cc65 generates, from `codegen.c` and from inline `asm()`, goes through `AddCodeLine`, which
parses it into a `CodeEntry` against the 6502 opcode table (`opcodes.c`, `OP65_*`, addressing modes `AM65_*`). That
table has no 65816 instruction (`JSL`, `RTL`, `REP`, `SEP`, `PEA`, `TCS`, `PHD` ...) and no 65816 addressing mode
(`4,s`, `(4,s),y`, `[dp]`, `[dp],y`, long, long,X). An unknown mnemonic stops the compile: "ASM code error: %s is
not a valid mnemonic" (`codeseg.c` line 315). The front end depends on the entries, not on text: it marks code
positions and removes or moves code already emitted (`GetCodePos`, `RemoveCode`, `MoveCode` in `expr.c` and
elsewhere), and labels are tied to entries.

Also: 200 lines outside `codegen.c` emit 6502 code directly, 188 of them `stdfunc.c`'s inline `strlen`, `memcpy`
and the like, which the native back end turns off, and 12 in `function.c`, `expr.c` and others, which it must
replace.

Question 5 went to the owner.

**Question 5** (2026-12-04): how native code reaches cc65's code buffer. (a) Teach the opcode table and the parser
the 65816's instructions and addressing modes, beside the 6502's; (b) keep native lines as unparsed text.
Recommended (a). The owner asked first:

> this is a fork, why would we care about up stream merges?

The answer given: BRIEF asks only that upstream *can* be merged "when there is reason to", and that the 6502
targets keep working; the plan had weighed merges more than that. (a) stands on its own reasons. Recommended from
here: upstream merges are a possibility, never a reason to complicate the design; the 6502 targets and upstream's
tests keep passing for their own sake. So the native back end is dispatched by a plain check at the top of
`codegen.c`'s `g_*` functions (the code in `codegen816.c`), not by renaming. The owner's answer:

> 5a, merges as recommended

## C1(a) progress (2026-12-04)

**The skeleton** (`cba222063`): `--native816`; the 65816's instructions and addressing modes in cc65's code buffer
(question 5a); `codegen816.c` for entry and exit, constants, locals, push, `int` addition and calls; arguments to
the convention (first in A and X, the rest in 2- or 4-byte slots); every `g_*` function not built yet, the
deferred increment and decrement, and computed goto stop with "The native 65816 back end can't compile ... yet",
so no 6502 code reaches native output. `test/oocc/run.sh`, run by `ci/check.sh`, compiles each `test/oocc/c/*.c`,
links it with `test/oocc/run816/crt0.s` and checks its exit code in run816: `return 42`; calls with two and
three arguments; calls nested in another call's arguments; `char` arguments extended by type; a `long` first
argument in A and X and a `long` in a stack slot; locals initialised and assigned, `int` and `char`. Also the
hand-written `abi/calls.s`.

**Seen to fail:** with the return address's 3-byte gap made 1 in `function.c`, five of the seven fail; a result
held to 43 is rejected; a `main` that leaves a byte too many on the stack is rejected.

**Changed from the plan:** the risk list said every test would check that S on return equals S on entry. It can't
be checked after the fact: a function that leaves S wrong returns by `RTL` to a wrong address, and the run crashes
or hangs (run816 exits 255 or 254), so every test's exit code already catches it. crt0's check was written,
shown never to fire (the unbalanced `main` hung instead), and removed.

**Not yet in crt0:** copying initialised data into bank 0 and clearing BSS (C0's F9), with the first globals in
C1(b).

## C1(a) review, round 1 (2026-12-04)

A fresh read-only reviewer, after the gate passed at `cba222063` on both architectures. It found the stack
accounting sound (nested calls with temporaries, returns and breaks from blocks, odd frames, small structs, K&R
definitions, `register` parameters, all run in run816), every SEP followed by a REP, the opcode enum in the
table's order, and no path where 6502 code reaches native output without an error. The builder's three doubts
(the first parameter as `SymHead`; K&R and `int f();` offsets; a char store's `SEP`) were each confirmed sound.

| # | Kind | Finding | The owner's disposition |
|---|---|---|---|
| F1 | minor, real | inline asm's `%o` gave the 6502's offset, one byte short of `n,s` | fixed |
| F2 | minor, guard | the 65816 instructions and modes were accepted for every CPU, changing upstream's `--cpu 65816` (its optimizer mistracked `xba`) | fixed: native only |
| F3 | minor, guard | no test read a long's words, so swapped A and X would pass; a char slot's extension by the caller is untested | fixed: `longwords.c`; the slot extension left for C1(c) |

The owner's answer: "as recommended". Fixed in `f9f0b3027`; each new test fails on its mutant.
Gate after the fixes passed at f9f0b3027 on aarch64 and x86_64 (10 native tests).

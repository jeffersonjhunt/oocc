# oocc: the One Off C Compiler — the project brief

The owner started oocc on 2026-12-04: a fork of [cc65](https://github.com/cc65/cc65) that adds a real **65816
C back end**, so the OO-2's operating system, OODOS 2.x, and its programs have an open C compiler of their own.
This brief was the starting point for the project's own planning; the agent and the owner working on oocc refined
it into stages.

**Status (2026-12-08): oocc 1.0.0**, the native 65816 toolchain for the OO platforms: the compiler, assembler,
linker and tools, the small and large data models, targets `none` and `oodos`, OOCLib and run816
([doc/release/1.0.0.md](doc/release/1.0.0.md); plans/release-1.0.md). The stage table below says which stages are
done.

## Why

OODOS 2.x is written in assembly and C (its decision D9) and runs on the OO-2's W65C816S. Its compiler decision
(D2) was tested in stage S1 (oodos, `hw/future/s1-toolchain.md`, branch `feat/s1-toolchain`):

- **vbcc** builds OOFS's library correctly, but only at `-O0`: its optimiser miscompiles 32-bit `~` and negation,
  and `-O0` had one code-generation bug of its own (a 32-bit mask). Its licence allows non-commercial use but needs
  the author's written consent to distribute a modified or ported vbcc, and the source of its assembler and linker
  is no longer downloadable. A native compiler on the OO-2 (D14) is blocked by that.
- **Calypsi** is closed source, x86-only, and its licence forbids publishing benchmarks.
- **No GCC or LLVM** back end for the 65816 is usable today (llvm-mos's 65816 work is one person's preview).

cc65 is under the **zlib licence**: it can be forked, changed and redistributed freely. Its assembler (ca65) and
linker (ld65) already handle the 65816, and they are the toolchain the OO-1's OODOS 1.x and the OO-2's BIOS ROM are
already written for. What cc65 lacks is a C back end that emits 65816 code: `cc65 --cpu 65816` today only sets the
assembler's CPU and still generates 6502/65C02 code.

**The goal:** oocc replaces vbcc as OODOS 2.x's compiler, and in time compiles itself on the OO-2 (D14).
Until it does, OODOS carries on with vbcc at `-O0`.

## The fork

- **Upstream:** cc65 `master` at **`02647328e`** (2026-12-04), cloned from `https://github.com/cc65/cc65`.
  **Superseded 2026-12-08** (the owner; [plans/clean-fork.md](plans/clean-fork.md)): oocc is its own fork, not
  upstream compatible, and takes nothing more from upstream. The `upstream` remote goes; the history stays, as part
  of the attribution.
- **The licence:** zlib. oocc's own code is under it too, "Copyright (c) 2026 Jefferson J Hunt @ OOE"
  (`LICENSE`); cc65's licence and the other origins' are in `licenses/`, and README.md's "Origins" credits them.
  Its terms bind the fork: keep cc65's notices, don't misrepresent the origin, and **mark altered source plainly as
  altered** (each altered file's header says so). The tools' banner is oocc's own: `<tool> (oocc) 1.0.0 - Git
  <sha>`.
- **The 6502 side:** gone (plans/clean-fork.md, 2026-12-08). The compiler is native only: its CPU is the 65816
  and its targets `none` and `oodos`. cc65's 6502 code generator, targets, platform libraries, samples, the other
  CPUs, o65 and xex, and the tools oocc doesn't ship are removed. ca65 and ld65 keep the 6502, 65C02, W65C02 and
  65816, in the `bin` and `o816` formats. The 1.0 notes list what went.
- **Repository:** Gitea, `jeffersonjhunt/oocc`, branch `main`. The owner's practice applies: branches, `--no-ff`
  merges on the owner's word, Gitea only (never GitHub), no force-push, no rebase.

## Version 1's scope: large code, small data

As planned at the start (1.0 has this, and the large data model of C4): the first target is the model OODOS needs
most and changes cc65's front end least:

- **Native mode**, with 16-bit A and index registers as the normal state (`REP #$30`); `int` 16 bits, `long` 32,
  `char` 8.
- **Code across banks:** every C function is called by `JSL`/`RTL`. Function pointers are 3 bytes (24-bit).
  OOFS's library alone is about 124 KB of code under vbcc, so this is required from the start.
- **Data in one bank:** data pointers stay 16 bits, within the data bank register's bank. A program's data,
  heap and buffers share one 64 KB bank in v1. Far data pointers are a later stage.
- **The stack:** the hardware stack with stack-relative addressing (`lda 3,s`) for arguments and locals, in place of
  cc65's zero-page software stack. (A proposal: decide it at the start, with measurements.)
- **The direct page:** the compiler's own pseudo-registers live on the direct page, addressed through D, never at
  fixed bank-0 addresses. **S1's lesson:** vbcc's indirect calls go through `JMP [abs]`, a bank-0 absolute, which
  breaks code shared between contexts with different direct pages. oocc's indirect calls must work with any D.
- **The ABI must fit OODOS 2.x** (oodos `hw/future/oodos2.md`): each program has its own direct page and stack in
  bank 0 (D2, D3); system calls are `JSL OS_CALL` in native mode with 16-bit registers, the function in X, carry
  set on error (D1); C reaches them through wrappers. Write the calling convention down before the code.
- **A target, `oo2`:** a `crt0`, the runtime helpers (32-bit multiply, divide and shifts, compares, switch), a
  first libc of `string.h` and what OODOS's own C needs, and an ld65 config. The first output is a flat binary at
  a fixed address (as the OO-2 ROM loads `BOOT.BIN` at `$010000`); relocatable programs (OODOS's `.816`, D3) come
  with OODOS's loader.
- **Not in v1:** far data pointers, floating point (stage CF, below), retuning the optimiser beyond correctness.

## How it is tested

- **A 65816 runner.** cc65's own tests run on sim65, which has no 65816. Recommended: run them on ooe-6502's
  65816 core (verified against the Harte 65816 test set) through ooe-6502's test API, as S1's `run816` did, rather
  than writing a second 65816 simulator. Its version is pinned (the test API is at 0.10.0 on ooe-6502 main).
- **cc65's test suite**, now oocc's corpus (`test/corpus/val`, `test/corpus/ref`, `test/corpus/misc`), compiled for
  the 65816 and passing. The 6502 runs went with the 6502 libraries and sim65 (plans/clean-fork.md, unit 2).
- **Regression tests for what S1 found** in other compilers: 32-bit `~` and negation; masking a 32-bit value to a
  byte; unsigned 32-bit constant compares at and above `0x80000000`; a loop mixing `int` with `uint16_t` when `int`
  is 16 bits (a real OOFS bug, fixed in oofs).
- **The acceptance test: OOFS's trial from S1.** oodos's `test/s1` (on `feat/s1-toolchain`) builds liboofs, runs
  mkfs, 120 creates, their lookups and a read-only remount on the emulated OO-2, and compares the RAM volume byte for
  byte with the Linux library's, and its COM1 lines with the host's. oocc passes when its build does the same.
- **The yardstick:** vbcc `-O0` on that trial: liboofs 123,749 bytes of code plus 11,183 of constants; mkfs
  2,987,480 cycles; a 4 KB node insert 5,431,967 cycles (median of 120); a lookup 184,967; the stack 581 bytes.
  oocc should be correct first, then at least as small and as fast. (Calypsi's figures can't be published: its
  licence forbids it.)
- **Testing in proportion to the change** (the owner, 2026-12-08; plans/testing-in-proportion.md):
  - while building, run the suites the change touches, by name;
  - a branch runs `ci/check.sh changed` once, at its end, on arm64 alone: the steps its committed changes choose by
    `ci/test-map.txt`, and the quick ones always. Not per commit, and not again after a merge of main unless what
    landed chooses the same steps or a conflict was settled by hand in code;
  - the native code generator and optimiser run the differential test at its full seed count (that shared compiler,
    assembler or linker code always ran the 6502 suites lapsed with them, plans/clean-fork.md unit 2; the
    assembler's and linker's code runs test/asm);
  - a release, or a commit offered to oodos as a pin, runs the full `ci/check.sh` on arm64 and on x86-64 (ren);
  - main after a merge runs nothing if the branch's check ran on that main; content (docs, plans, comments) runs
    nothing; one check per host at a time;
  - a new test guards behaviour someone could plausibly break, and is seen to fail only where it guards something
    that matters and it isn't plain from reading it that it can fail;
  - a refactor shows it changes no output with `ci/identity.sh <base>` (a developer's tool, not a check step): the
    libraries, the corpus in four modes, compiled, assembled and linked, and with `--oodos` oodos's three programs,
    against the base's; it lists each changed path it doesn't cover (a tool's source is covered only where its
    changed lines ran, by gcov) (plans/testing-after-1.0.md, answer 2);
  - reviews (the owner, 2026-12-09; plans/testing-after-1.0.md, answers 3, 4 and 6): a unit whose only claim is "no
    output change", shown by `ci/identity.sh` reporting SAME (no difference, and no changed path it doesn't cover:
    NOT COVERED is not SAME), gets no adversarial review; a change to
    behaviour, an interface or what a user sees keeps its one round, and docs about to become the authority keep
    theirs, against the code;
  - review findings that are doc or comment fixes, or nits, are fixed without asking and listed in the report; those
    that change behaviour, a test's meaning or what a user sees, and anything disputed, go to the owner first; a
    builder's questions whose recommendation is "as planned" are reported, not asked;
  - a fix gets a second review only when it is to code the review found wrong.

## Stages, proposed

| Stage | What | Done when | Status (1.0) |
|---|---|---|---|
| **C0** | The fork set up: builds on Linux (arm64 and x86-64), upstream's tests pass unchanged, the altered-version notices, a CI script; the 65816 runner on ooe-6502's test API | upstream's suite green; a hand-written 65816 program runs in the runner | done (2026-12-04) |
| **C1** | The 65816 code generator for v1's model: expressions, 16- and 32-bit arithmetic, calls by JSL/RTL, locals and arguments by stack-relative addressing, function pointers, switch | cc65's `test/corpus/val` and `test/corpus/ref` pass for the 65816 | done |
| **C2** | The `oo2` target: crt0, runtime, a first libc, the ld65 config; the OOFS trial | OOFS's trial byte-identical to the host's; sizes and cycles against vbcc's | done (2026-12-05) |
| **C3** | The optimiser for 65816 code: peephole passes for 16-bit idioms | measured gains, no regressions | done |
| **C4** | Far data pointers (a `far` qualifier or a large data model) | tests for data across banks | done, as the large data model (`--data-model large`); no `far` qualifier |
| **C5** | Self-hosting on the OO-2 (OODOS's D14): oocc compiled by oocc, run under OODOS 2.x | after OODOS 2.x has a loader, files and a C library | not started |
| **C6** | oocc programs under OODOS 2.x (added 2026-12-06): the hosted C library, oocc's PDCLib-based library (OOCLib since the clean fork's unit 6) with an OODOS back end (oodos's `hw/future/oocc-programs.md`; plans/c6-oodos-programs.md) | `test/corpus/val` and `test/corpus/ref` pass as `.816` programs on the published OODOS card | done: test/oodos's suites in ci (programs OODOS can't run listed) |
| **CF** | Floating point (added 2026-12-04, after C2): `float` through the front end and the native code generator, the helpers, software floating point, the OOAP card's path, `math.h`, `printf`'s `%f`/`%e`/`%g` and `strtod` | C programs use the OOAP when it's fitted and run the same without it | not started (after 1.0) |

When C2 passes, OODOS's D2 is reopened: the owner chooses whether oocc replaces vbcc. **C2 passed (2026-12-05), and
the owner kept vbcc: "Keep vbcc for now and revisit"**, after C3 (plans/c2-oo2.md; oodos `hw/future/oodos2.md`, D2).

### Stage CF: floating point (the owner, 2026-12-04)

The owner: "it would be weird if the only thing that used the OOAP was GW-Basic. So at some point our platform
specific C compiler should at least support that." cc65 has no floating-point arithmetic (constants only), so this
is new work in the front end, the code generator and the library. The OOAP (`oo-2/hw/expansion/ooap-emulator-spec.md`)
loads and stores IEEE binary32 (format 1), rounds nearest-even and to 24 bits on request, and has commands for
`sqrt`, `sin`, `cos`, `tan`, `atan`, `atan2`, `exp`, `ln`, floor and truncate; it has no binary64, flushes
denormals, saturates infinity and turns NaN into 0, and its text conversions are GW-BASIC's, not C's. The card is
optional, and ooe-6502 doesn't model it yet (its OO-2 machine file's `ooap` line waits for the model).

Starting points, to be put as questions when the stage is planned:

1. **The compiler doesn't know about the card.** `float` arithmetic becomes calls to runtime helpers, as `long`
   multiply and divide are (C1(c)); the library decides between software and the card.
2. **Software by default, the card when fitted.** The library finds the card by its ID at startup and switches the
   helpers and `math.h` to it. The software path comes from a proven permissive library (Berkeley SoftFloat, BSD,
   or a smaller one) and is what run816 tests until ooe-6502 models the card.
3. **`double` the same as `float` (32 bits) at first**, as small compilers often make it (AVR's GCC did). C asks
   more of `double`, so this is chosen on purpose; a 64-bit software `double` can follow if anything needs it.
4. **A stage of its own, after C2**: C1 and C2 don't need floating point (cc65's suite avoids it; OOFS uses none).
   It depends on ooe-6502's OOAP model for the card's path.

**The OO-AP rule (the owner's answer 9, 2026-12-06):** a C program is built either for the OO-AP or for software
floating point. One built for the card checks for it at startup and, if it's absent, switched off or too old,
reports that it requires the OO-AP and exits: no silent fallback. This replaces starting point 2's switch at
startup. CF pins ooap-0.1 for `ooap.h` and the test vectors (ooap's `docs/plan.md`, section 4), and waits for
ooe-6502's OO-AP model (APE1).

C1(e)'s library was built with this stage in mind, and `printf` keeps a place for `%f`. Its floating-point parts,
switched off at first, were removed in the clean fork's unit 6 (plans/clean-fork.md): the headers keep their
declarations under `_OOCLIB_NO_FLOAT`, and this stage brings back what it needs from PDCLib by hand.

## Where things are

- **oodos** (`~/workspace/oodos`, Gitea `jeffersonjhunt/oodos`): `hw/future/oodos2.md` (D1, D2, D3, D9, D14),
  `hw/future/s1-toolchain.md` and `test/s1` (on `feat/s1-toolchain` until it merges), `oo2/backplane.inc` (the
  OO-2's register map).
- **ooe-6502** (`~/workspace/ooe-6502`): the emulator, its 65816 core, the test API (`components/test_api`), the
  OO-2 kits (`oo2/0.6`, BIOS 0.7 in review).
- **oo-2** (`~/workspace/oo-2`): the OO-2's spec (`hw/design.md`) and its BIOS (`backplane/bios`, ca65).
- **oofs** (`~/workspace/oofs`): the library the acceptance test builds.

## Questions for the owner, at the start

1. **The tools' names:** keep `cc65`, `ca65`, `ld65` and the rest as they are (simplest, and upstream merges stay
   easy), or rename (`oocc`, ...)? Recommended: keep the names; the project and its banner say oocc.
2. **Upstream:** offer the 65816 back end to cc65 when it works, or keep it in the fork? Recommended: decide after
   C2.
3. **The stack:** hardware stack with stack-relative addressing (recommended), or keep cc65's software stack?
4. **Public or private** on Gitea, and whether GitHub's daily mirror should carry it.

# C6: oocc programs under OODOS 2.x — the hosted C library — plan

**The source:** oodos's plan `hw/future/oocc-programs.md` (oodos origin/main 793b7cf), decided by the owner on
2026-12-06 and handed to oocc the same day. It is the authority for **what** is built: the system layer's mapping
onto OODOS functions, `fopen`'s modes onto `FSO_` flags, OODOS's errors onto `errno`, the console's line ends, the
heap's arenas, `argv` (`argv[0]` is `""`; spaces split, double quotes keep spaces and are removed, no escapes).
This file says **how** oocc builds it, and records oocc's own questions. OODOS's interfaces are frozen at 2.0: if
anything here needs an addition there, it stops and goes to the owner.

**Its place (the owner, 2026-12-06, "as recommended"):** after C4(e) (the large model's speed, in progress), before
the code-splitting unit. A stage of BRIEF's own, C6. The large data model it needs is C4's, merged.

## The card

The suites run on the **published OODOS 2.2 card** from S3, pinned by its sha256 (the owner: as recommended, 2.2
from the start rather than the 2.1 oodos's plan names; 2.2 adds only Tab in the shell):
`oo-2/oodos/2.2/oodos2-2.2.img.gz`, gzip sha256
`3de91a5466f1a61a31a741e6db248a927e1eaf14762f97ce70a413510c2ff63e`. Fetched and checked as ci/fetch-pin.sh fetches
the others, cached, never built. A later card is a change of its own. oodos updates its own plan's answer 3 (the
owner tells it).

## Branches (oodos's plan's order)

- **C6(a), `feat/c6a-oodos`:** parts 1-4 (crt0 for OODOS, the system layer `libsrc/native816/oodos/`, the heap over
  `MEM_ALLOC`, the link) and a first program run under OODOS on the card: files, the heap across banks, `argv`, time
  and exit codes, its output compared with gcc's.
- **C6(b):** part 5, `test/val` and `test/ref` as `.816` programs on the card; figures beside vbcc's.

## Questions for the owner

1. **How a program is built.** (Revised 2026-12-06 on the owner's point: no Python on OODOS or the OO-2, and oocc
   compiled by oocc is to run under OODOS, stage C5, so the tool chain can't depend on Python or a shell script.)
   - (a) **ld65 writes `.816` itself**, a new output format beside its `bin`, `o65` and `xex` (`src/ld65/o816.c`,
     chosen by the link config's `FORMAT`). ld65 already knows every relocation from its fixups, so it writes the
     table directly (high byte, bank byte, 24-bit address, ch. 6) in one link. **And `cl65 -t oodos`**, a cc65
     target: the large model, `lib/oodos.lib`, `oodos.cfg`, one command from source to `PROG.816`. Both are C, so
     they come along when oocc is built by oocc. oodos's `mk816.py` stays as a host-side check in oocc's gate only:
     the same program made both ways, and both files checked with `mk816.py --dump` (as the loader checks them);
     the card's own loader is the final check.
   - (b) A shell script driving oodos's `mk816.py` (the earlier recommendation): quickest now, but Python and the
     shell don't exist on OODOS, so it would be replaced before C5.

   **Recommended: (a).** A new ld65 format is upstream's own pattern (o65 is the model for it), and it's the only
   one of the two that survives self-hosting. It adds a part to C6(a): the format and the target, before crt0.
2. **Models.** OODOS never gives a program its data in bank 0, so **only the large model** is built for OODOS
   (`lib/oodos.lib` is large, and the model guard refuses a small object). **Recommended: large only.**
3. **How the suites run on the card.**
   - (a) A runner program, built by oocc, that runs each test by `PROC_RUN` from a list in one boot and prints each
     one's exit code; the test's own output goes to the console. The programs go on a volume made by oofs's
     `mkfs.oofs` and `oofs cp` (from the oofs pin), beside the card, as oodos's own `test_oo2_run` does. A harness
     in oocc (ooe-6502's test API, as `test/oo2/s1` is) boots the card, starts the runner, and splits the console's
     output by test.
   - (b) Each test typed at the shell, one at a time.

   **Recommended: (a).** `PROC_RUN` gives the exit code and how the program ended, one boot runs hundreds of
   programs, and it is the way oodos tests its own loader.
4. **The stack.** OODOS gives 4 KB unless the header asks (at most 16 KB, in bank 0's pool).
   - (a) 4 KB by default, as OODOS's; a program asks for more at link time (a linker symbol `mk816.py --stack`
     reads). The suites ask for what they need.
   - (b) 16 KB for every program.

   **Recommended: (a).** Bank 0's pool is shared by every running program; most need little.

## Not this stage

OODOS's own C moving to oocc (after D2, if oocc replaces vbcc); floating point (CF, waits for ooe-6502's OO-AP
model); the code-splitting unit (after C6).

## The owner's answers (2026-12-06)

**Question 2 (models): large only** (the owner: "large only for OODOS programs is fine. A program-bank 'near' model
is deferred, to revisit later").

**Question 4 (the stack): (a), widened.** The owner's words, recorded whole:

1. "A 4 KB stack by default, up to 16 KB at link time" is correct. The .816 header's stack field is 0 for the
   default 4096 bytes, at most 16384 (Programmer's Guide, 06-the-816-format.md). Today mk816.py --stack N sets it.
   mk816.py is being replaced by a native C tool that runs on OODOS and the OO-2, so oocc's link step should set the
   header's stack field through whichever tool makes the .816, not depend on mk816.py itself.
2. Let programs ask for less, not only more. A program's stack comes from bank 0's pool, shared by every running
   process. With 4 KB stacks about 10 programs fit at once; with 1 KB, about 25. The scheduler plan (oodos
   hw/future/sched.md, unmerged) has GUI programs default to 1 KB. Please: make the link option accept any size
   from one page (256 bytes) up; say in the docs that a stack is shared bank 0 memory, so don't take 16 KB just to
   be safe; ideally, have the toolchain report a program's deepest stack use (the emulator can measure it), so sizes
   are measured, not guessed.
3. What the stack holds. OODOS's calls run on the kernel's own stack, so a call costs the program only its JSL's 3
   bytes plus what it pushes itself. The program's stack holds only its own locals, arguments and return addresses.
   In the large model each pointer argument is 4 bytes, so C uses more stack than assembly. 4 KB is a sensible
   default for C.
4. Overruns. Nothing catches a stack overflow today. An overrun writes into another process's memory in bank 0. The
   scheduler plan now proposes a guard word under each stack, checked at every task switch (question 18, not yet
   decided). It won't catch a large local array that jumps over the guard. A compiler-side stack check (such as
   -fstack-check), optional and per program, would complement it. A later item if you want it, not needed for the
   first OODOS stage.
5. Data model: large only for OODOS programs is fine.

**So C6 does:** the stack size a link-time setting (a linker symbol, `__STACKSIZE__`, as cc65's targets have) from
256 to 16,384 bytes, written into the header by whatever makes the `.816` (question 1's answer); the docs saying a
stack is shared bank 0 memory; the suites' harness reporting each program's deepest stack use (run816 and the
S1 harness already measure it). **Later, not C6:** an optional compiler stack check.

**Question 1 (how a program is built): (a).** The owner: "No that was we as in you and me and oocc project are
placing mk816.py native C tool. using cl65 -t oodos is fine." So the native C tool that replaces `mk816.py` is
oocc's: **ld65 writes `.816` itself** (a new output format, `src/ld65/o816.c`), and **`cl65 -t oodos`** is the one
command from source to `PROG.816`, the stack size included. It runs wherever ld65 does, on the host now and under
OODOS when oocc is self-hosted (C5). `mk816.py` stays as a host-side cross-check in oocc's gate until oodos retires
it; oodos's own programs (vbcc, ca65) move to ld65's format when oodos chooses.

**Question 3 (how the suites run): (a)** (the owner: "sounds fine"): a runner program built by oocc runs each test
by `PROC_RUN` in one boot, reporting each exit code, on a volume made by oofs's tools beside the pinned card; the
harness reports each program's deepest stack use.

All four answered: C6(a) can start once C4(e) is merged.

## C6(a) progress

- **Part 0, ld65 writes `.816`:** done (`src/ld65/o816.c`, `FORMAT = o816`, a `FORMATS { o816: ... }` section).
  Relocations from the fields themselves, each evaluated with one segment moved a page, a bank and to its last page;
  a field that moves in no way the format has, or with two segments, is refused with the reason, module and line. A
  high byte with the bank above it (farmove.inc's `PEA`) is written as mk816.py sees it, a long relocation at the
  byte before. A hand-written sample with every kind, and a hello program linked with `oodos.lib`, are
  byte-identical to mk816.py's (`python3 -I`, the oodos pin) from the same objects.
- **Part 1, `cl65 -t oodos`:** done. `--native816 --data-model large`, `__OODOS__`, `include/native816` searched
  first, `oodos.lib` and `oodos.cfg`, `PROG.816`; `--stack-size N` gives `-D __STACKSIZE__=N`, refused by ld65
  outside 256-16,384. A small-model object fails to link (`__oocc_model_small` unresolved).
- **Parts 2-5, crt0, the system layer, the heap, `oodos.lib`/`oodos.cfg`:** done (`libsrc/native816/oodos/`,
  `cfg/oodos.cfg`). Ctrl-D at a line's start is the console's end of file: oocc's choice.
- **Pins:** ooe-6502 to cc9634a (kit oo2/0.11): the S1 trial unchanged in both models. oofs to 2e75c89 (format
  1, which OODOS 2.x needs): S1 still passes, liboofs a little larger (the commit gives the figures).
- **Part 6, the first program:** `test/oodos/run.sh`, in the gate. The card fetched and checked
  (`ci/fetch-card.sh`, `test/oodos/card.pin`). The harness (`harness.cpp`) boots it on kit oo2/0.11 with an OOFS
  volume (the oofs pin's `mkfs.oofs` and `oofs`) as `TESTS.IMG`. `RUNNER.816` (C6(b)'s too) runs `FIRST.816`'s
  seven runs by `PROC_RUN`: argv, files, heap, time, echo, exit 7, return 42. COM1 is the host gcc build's, line for
  line. The deepest stack: 131 to 292 bytes of 4,096. About 20 s.
- **A library bug it found, fixed (the owner: "fix it"):** PDCLib's `_PDCLIB_prepread` refused any stream with
  `_PDCLIB_FAPPEND`, so `"a+"` couldn't be read (EBADF) in any native library. The flag is out of the mask.
  `test/oocc/c/fileio.c` checks it in both models (exit 28 before, 42 after) and that `"a"` still refuses a read.
  Recorded in `pdclib/README-oocc.md`.
- **The cross-check:** `test/oodos/ld65.sh`, in the gate. `kinds.s` (every relocation form), `FIRST.816` and
  `RUNNER.816`, by ld65 and by the pinned mk816.py, agree field by field (`cmp816.py`). The stack's bounds, two
  addresses the format can't relocate, and a small-model object are refused.
- **Guards seen to fail**, each against its mistake, then put back:
  - a high relocation written as a bank: `ld65.sh` 3 failed, and `run.sh`'s runner never ran;
  - `--stack-size 255` accepted: `ld65.sh`;
  - argv's quotes kept: `run.sh`, `["two words"]`;
  - `"a"` opened with `FSO_TRUNC` for `FSO_APPEND`: `run.sh`, the file cut;
  - `E_EXISTS` as `EIO`: `run.sh`;
  - a block of its own without its extra byte: `run.sh`, `malloc 65530: had`.
- **Part 7:** `doc/oodos.md`.
- **Identity against main (9a9d4aaea):** both built at one path with the same file times and `BUILD_ID`, then
  compared object by object.
  - All 24,706 library objects match, setting aside each object's own assembly and file times, time.h's recorded
    size (its `__OODOS__` line), and atmos's `tapehdr` (`.time` in its bytes).
  - The exception is the two `_PDCLIB_prepread` objects: one byte, `and #$0E30` to `#$0E10`.
  - The compilers' output is identical on 172 native compiles (`test/oocc/c`, both models, with and without `-O`)
    and 318 6502 compiles (`test/val`, sim6502, `-Osir`).
  - The suites' counts are as they were: the a+ check went into `fileio.c`.
- **The gates (16d1684ad):** local (aarch64) passed, 3 min 8 s; remote (the x86-64 build host) passed, 13 min 47 s.
  - Their first run (a56ed1b4f) failed remotely. x86-64 gcc evaluated `first.c`'s printf arguments right to left,
    so the host build reported errno before the call it reports on. The calls now come first. The library was not
    at fault.
- **Review, round 1 (the owner: "as recommended", 2026-12-06):**
  - **F1, fixed (1e8522e32):** the loader may put the data segment on any page of its bank, its last too. A data
    segment of whole pages could then end on the bank's last byte with its last object (spec 9.3; one past it wraps,
    9.5). ld65 now gives a rw memory area whose size in memory is whole pages one byte of BSS more. The
    reviewer's repro, a page-multiple data area from a `static char` array, comes out a byte bigger (7,424 to
    7,425 with this library). Code areas aren't padded, since `oodos.cfg` keeps RODATA in the rw data area; there
    is no separate rodata segment. `ld65.sh` checks 256 bytes become 257 and 300 stay 300. Without the pad it
    failed: "256 in memory, not 257". `cmp816.py` allows ld65's data segment that one byte over mk816.py's.
  - **F2, fixed (a098d0be8):**
    - `FIRST keys`: Backspace, including at a line's start.
    - `FIRST tmpfile`: written, rewound, read, there while open, gone once closed.
    - `FIRST ret`: an atexit function that must print after main's return.
    - All are compared with the host.
  - **F3, documented:** `o816.c`'s comment and `doc/oodos.md`. A field is classified by moving each segment a page,
    a bank and to its last page, so a non-linear use such as `^sym >> 1` can look constant and be written
    unrelocated. mk816.py has the same limit, and no compiler output does this.
- **^Z (the owner, 2026-12-06):** "Ctrl-D at the start of a line as end-of-file on the console stays as it is. Also
  treat $1A (^Z) from CON_IN as end-of-file, anywhere in the input": at a line's start or mid-line. A pending
  partial line is returned first, as with Ctrl-D's usual Unix rule, and the next read gives EOF. Why: from OODOS 2.3
  (scheduler stage P8, oodos `hw/future/sched.md` question 20), a program whose input is redirected from a file gets
  $1A on every CON_IN past the file's end, and CON_STATUS says 1 then.
  - Done in f0b0ba9e7. `FIRST keys` types ^Z at a line's start and mid-line, then Ctrl-D, with clearerr between.
    The host reads the same rounds from a file through stdio, its end mid-line in the second.
  - Seen to fail with ^Z ignored, and with ^Z honoured only at a line's start: the keys run never ended.
  - Documented in `doc/oodos.md`.

## C6(b): the suites under OODOS (the owner's go, 2026-12-06: "go C6(b)")

On branch `feat/c6b-suites`, off main e03ee966e (C6(a) merged). Part 5 of oodos's plan: cc65's `test/val` and
`test/ref` built by `cl65 -t oodos` as `.816` programs, run by C6(a)'s `RUNNER.816` by `PROC_RUN` on the pinned 2.2
card, each one's exit code and output compared as the native suites compare them today (`test/ref`'s with gcc's).
The same skips as the large model's native suites, each with its recorded reason; anything that fails only under
OODOS is a finding, brought to the owner before any change. Figures, records not gates: each program's deepest
stack use (the largest named), the suites' run time, and code sizes; vbcc's beside them only where oodos's pinned
vbcc set-up makes it cheap. In the gate on both hosts. Done: both gates, a fresh adversarial review.

## C6(b) progress

- **`test/oodos/suites.sh`**, in `ci/check.sh` (the owner's answers below).
  - Every program the large model's native suites run optimised is built by `cl65 -t oodos -O`, and run: 289 of
    test/val (285 to pass, and the 4 of `LARGE_MODEL` for their stale check) and 54 of test/ref. `compare-rev32` is
    built for its stale check. gcc builds test/ref's references with test/ref/Makefile's flags.
  - They run in batches, a volume and a boot each, all at once (the CPU count, and one more for the guards). Each
    batch has `RUNNER.816` by `PROC_RUN`, from the volume's root, which holds test/ref's `*.in`.
  - Compared as the native suites compare them: exit 0 (code 0, how 0), and test/ref's output against gcc's by
    isequal.
- **The skips are the native suites' own:** `val.sh --skips` and `ref.sh --skips` print them with their reasons
  (the lists moved into a function each; the suites' counts unchanged). The stale checks are made under OODOS too:
  `compare-rev32` still overflows its code bank under `oodos.cfg` (the library's code is a segment of its own
  there, but the program's own is still over 64 KB), and each of `LARGE_MODEL` must fail as val.sh records.
- **The harness** (`harness.cpp`, `runner.c`):
  - `-x CYCLES` is a run's limit. Past it, the transcript gets the run's exit line "a hang", and the harness boots a
    new machine and starts `RUNNER -s N` after that run; it fails, rather than loop, if the runner runs it again.
  - `-d DIR` takes each program's stack from its `.816` header.
  - A program that never starts is seen by its exit line.
  - The suites give a run 1,000,000,000 cycles, not run816's 400,000,000. COM1 costs about 7,400 cycles a byte,
    which run816 doesn't charge: lib_common_strndup's 77 KB of output takes 592,000,000.
  - A wall-clock `timeout` of an hour backs it all.
- **Guards, each seen to fail against its mistake, then put back:**
  - a listed program that passes (`add1` in `LARGE_MODEL`): "listed as failing ... but under OODOS: code 0 how 0";
  - a listed program that fits (`add2` in `LARGE_BIG`): "fits under OODOS: take it off";
  - a listed program not in test/val: "isn't in test/val";
  - the runner ignoring `-s`: the harness stopped ("ran G/hang.816 again after it hung"), and the guards after the
    hang had no exit lines, in the usual minute;
  - the verdict checking only "how 0": "the guard three passed";
  - the verdict comparing a run's output with itself: "an output with a line changed passed" (cf's run judged again
    with its last line altered);
  - the splitter not knowing the hang line: "the guard hang wasn't reported";
  - the runner losing how a program ended (how 0 for a fault): "the guard fault wasn't reported as code 8 how 2";
  - a program linked with a stack it overruns (`lib_common_strndup` with `--stack-size 256`, through `STACKS`):
    "253 bytes of 256 ... (reached its bottom)".
- **Results before the owner's answers (70a6d645c, aarch64 and x86-64 alike):**
  - test/val: 281 passed, 4 failed, 33 not run (listed), and one stale check failed (pptest3);
  - test/ref: 54 passed, 0 failed, 7 not run.
- **Findings for the owner** (no change made; answered below):
  1. **Four test/val programs fail only under OODOS:** `lib_common_pmemalign`, `lib_common_realloc`,
     `lib_common_strdup` and `lib_common_strndup`. Each expects a large allocation to fail once the heap holds
     another: a second 32 KB block, `realloc` to 58,000 bytes, a 40,000-byte `strdup` or `strndup`. The native large
     model's heap is one bank, so it fails there. OODOS's heap takes memory from OODOS as it's needed, and gives a
     block over 4 KB memory of its own (doc/oodos.md), so here they succeed. A repro: `malloc(32768U)` twice, then
     `malloc(40001UL)`. Natively: got, NULL, NULL (exit 0). Under OODOS: got, got, got (exit 1). The library works as
     designed; the tests assume a bounded heap.
     - **Proposed:** an OODOS-only list in `suites.sh`, with a stale check like `LARGE_MODEL`'s. Each is built and
       run, and must fail as recorded (exit 1, with its message). The reason: "it expects an allocation to fail
       that OODOS's heap can meet (doc/oodos.md)".
  2. **pptest3 passes under OODOS** (exit 0), where the native large model records exit 254. It passes a pointer
     for `%d`, which is undefined, and `%s` then reads a pointer out of line into some bank. Under run816 that bank
     is unmapped and strlen runs to the cycle limit. On the OO-2 it is RAM, and a zero ends the string at once
     ("x1= 23892, x2= "). The stale check fails on it.
     - **Proposed:** pptest3 not run under OODOS, without a stale check, since its result depends on what that bank
       holds. The reason: the native list's, "%s reads a pointer out of line".
- **Figures (aarch64; records, not checks):**
  - **Stack:** the deepest run used 281 bytes of 4,096 (`lib_common_strndup`); the median 110 to 111 bytes over
    343 runs. The figure moves a byte or two between runs, since interrupts land at different points. No program
    needs more than the 4 KB default; none is linked with `--stack-size`.
  - **Time:** 5,876 million cycles in the runs (the longest `lib_common_strndup`, 592 million). On aarch64 (16
    CPUs), 17 boots at once take 51 s, and the script about 62 s with its builds. **On the x86-64 build host (4 CPUs),
    5 boots take 591 s, and the script 612 s:** the same results, but over the 5 minutes the gate allows.
  - **Proposed split:** the gate runs a sample, all of test/ref (the file and console programs) and every fourth
    test/val program, with the guards and the stale checks (about a third of the cycles: about 3.5 minutes on x86,
    under 30 s here). A script of its own, `ci/oodos-suites.sh`, runs the whole, by hand or nightly.
  - The cycle and stack figures move with the batching (aarch64's 17 batches against x86's 5). The x86 run's
    deepest was 334 bytes (`wf1`), its median 123, and its runs took 7,273 million cycles. A program's
    neighbours in its batch, and where the interrupts land, change what it measures.
  - **Code:** 343 programs. Each program's own code: the median 680 bytes, the largest 63,097 (`compare-rev31`).
    The library's (LIBCODE): the median 23,202, the largest 27,899. The data in memory: the median 7,080 bytes.
  - **vbcc:** none. oodos's vbcc set-up (`tools/toolchain/build.sh prog816`, the oodos-s1-vbcc image) links an
    OODOS program with `oodos2/lib` alone: `os.h` and five functions of vbcc's library. It has no hosted C library,
    so test/val and test/ref can't be built as vbcc `.816` programs. Compile-only code sizes would need that image
    in the gate, and wouldn't be like for like.

## The owner's answers on C6(b) (2026-12-06)

The owner: **"as recommended"**, on the four decisions. As they now stand:

1. **The four heap tests** (`lib_common_pmemalign`, `lib_common_realloc`, `lib_common_strdup`, `lib_common_strndup`):
   an OODOS-only list, `OODOS_HEAP` in `suites.sh`. They are run and checked against each test's recorded failure
   (`oodos_fails`: exit 1 and the test's message), with a stale check that flags an entry that starts passing, like
   the large model's list. Why: OODOS's heap takes more memory from OODOS when it needs it, so the large allocation
   the test expects to fail succeeds.
2. **pptest3:** not run under OODOS (`OODOS_SKIP`), and no stale check for it. It passes a pointer for `%d`, which is
   undefined in C, and its result depends on the contents of a stray bank.
3. **Gates:**
   - arm64 (`ci/check.sh`): the full suites under OODOS.
   - x86-64 (`ci/remote.sh`): a sample. That is all of test/ref, every fourth test/val program, and the guards.
   - `ci/oodos-suites.sh HOST` runs the full suites on x86-64 when wanted.
4. **fsck.oofs on the test volume** after the file programs; a volume that fails the check fails the run.

### Done (C6(b), after the answers)

- **1 and 2:** `suites.sh`'s `OODOS_SKIP` and `OODOS_HEAP`, which override the native lists' kinds for those
  programs; each name must be in test/val.
- **3:** `OOCC_OODOS_SAMPLE=N` takes every Nth of test/val's judged programs, with all of test/ref and the guards.
  The stale checks that run programs (`LARGE_MODEL`'s, `OODOS_HEAP`'s) are left to the full run: they aren't in the
  owner's sample, and `lib_common_strndup` alone takes 592 million cycles. compare-rev32's, a link, is made in both.
  `ci/check.sh` sets 4 when `uname -m` is x86_64 (or amd64), and 1 otherwise.
- **4:** `harness.cpp -v FILE`. Once the runner has ended, the harness types `CD SYSTEM:/` and `MOUNT T: /D` (what
  was waiting written, the volume marked clean, nothing said). It then reads TESTS.IMG back from the card it holds
  in the slot (a `MemoryMedia`). `suites.sh` runs `fsck.oofs -n` (the oofs pin's, built here) on each batch's
  volume; any exit but 0 fails the run with what fsck said. A batch that booted again after a hang (the guards')
  is checked as its last boot left it.
  - **Seen to fail, twice, then put back:**
    - The harness reading the volume back without the unmount: every batch's "isn't clean: error: the volume
      wasn't cleanly unmounted (CLEAN is clear)", some with "the intent log holds 2 transactions".
    - A damaged volume: in the run's scratch copy, `AFTER2.IMG`'s header at byte 1040 (its free-block count)
      overwritten before the check. The result was "batch 2's volume isn't clean: error: the primary header's CRC is
      wrong".
- **Results (aarch64, full):** test/val 281 passed, 0 failed, 37 not run (listed); test/ref 54 passed, 0 failed,
  7 not run (listed); every volume clean. 59 s; 5,861 million cycles in the runs.
- **The sample (aarch64, 4 jobs as on the x86-64 build host):** test/val 71 passed, 37 listed, 210 not in the sample; test/ref
  54; 53 s; 2,514 million cycles, 43% of the whole.
- **The whole on x86-64** (`ci/oodos-suites.sh <user>@<x86-64 host>`, 6a26d8beb, 4 CPUs): the same counts,
  every volume clean. The suites took 575 s (590 s with the export and build), and the runs 7,265 million cycles. The
  deepest stack was 444 bytes (`R/goto`), the median 123.
- **The gates (0e8e3ef78):**
  - Local (aarch64, 16 CPUs) passed in 265 s. The whole suites took 68 s: val 281 passed, 0 failed, 37 not run
    (listed); ref 54, 0, 7.
  - Remote (the x86-64 build host, 4 CPUs) passed in 1,099 s. The sample took 264 s: val 71 passed, 0 failed, 37
    listed, 210 not in the sample; ref 54, 0, 7.

## The owner's answers on the C6(b) review (2026-12-06)

The owner: **"as recommended"**. Each finding's disposition:

- **F1, fixed:** `test/oodos/run.sh` checks its volume with `fsck.oofs -n` after FIRST's runs. The harness's `-v`
  unmounts the volume and reads it back. A missing image, or any exit but 0, fails the run.
  - Seen to fail, then put back: with the read-back volume's header damaged at byte 1040, the result was "FAIL: the
    volume isn't clean: error: the primary header's CRC is wrong", and "OODOS programs: FAILED".
- **F2, fixed:** `suites.sh` removes an OUTDIR's old `com1-*.txt` and `stack-*.txt` with its `val` and `ref`.
  - Seen to work: a planted `com1-99.txt` (add1, exit 1) and `stack-99.txt` (its bottom reached) were gone, and the
    run passed.
- **F3, fixed:** the transcript parser (`split_runs`) closes an open program at each file's start and at another
  `run:` line, so that program has no exit line. Each program and guard must have exactly one exit line, not just
  the right total.
  - Seen to work on the reviewer's input (`suites.sh --split`). com1-0 is "run: V/a.816, partial"; com1-1 is
    "run: V/b.816, ok, exit, run: V/c.816, exit". The old parser gave "V/a.816 code 0 how 0" and "V/c.816". The new
    one gives "V/b.816 code 0 how 0" and "V/c.816 code 0 how 0", with b's output "ok", a's "partial", and no exit
    line for a.
- **F4, fixed:** the comment says the full run is ci/check.sh on arm64, or ci/oodos-suites.sh.
- **F5, fixed:** the full run reports the 7 model and heap programs apart. The result: "281 passed, 0 failed, 30 not
  run (listed), 7 run as expected failures". In the sample they stay under not run.
- **F6, fixed:** a size entry's `sed '$d'` runs only when its build failed, so it deletes only its own line.
- **F7, part fixed, part documented:**
  - `suites.sh` and `run.sh` remove their work folder, and run816.sh's (now a `mktemp -d` of theirs), on exit by a
    trap.
  - The stack-bottom check loops over a quoted glob with `grep -c` per file, so an OUTDIR with spaces is safe there.
- **The rebooted batch, documented** (`suites.sh` at its fsck step, and here): a batch booted again after a hang is
  fsck'd only as its last boot left it. In a passing run only the guards' batch restarts, and no guard writes a
  file. A future expected-hang entry (an exit 254 listed) would leave a volume unchecked, so reconsider this then.
- **The sample, documented** (here and in doc/oodos.md): the x86-64 sample omits the stale checks that run programs.
  arm64's gate and `ci/oodos-suites.sh` run them.
- **The gates after the review (5bcf65dbc):**
  - Local (aarch64) passed in 260 s. The suites step took 67 s: val 281 passed, 0 failed, 30 not run (listed),
    7 run as expected failures; ref 54, 0, 7.
  - Remote (the x86-64 build host) passed in 1,102 s. The sample took 265 s: val 71 passed, 0 failed, 37 not run
    (listed), 210 not in the sample; ref 54, 0, 7.

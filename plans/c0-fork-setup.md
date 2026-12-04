# C0: the fork set up — plan

Branch `feat/c0-fork-setup`, off `origin/main` 5fff3c4c7. Lifecycle: tier `undeployed` (ships nothing to a
runtime: build, CI and test tooling), class `behaviour` (the banner and the runner decide what the tools do).

**Done when** (BRIEF.md's C0): upstream's suite is green, unchanged, on arm64 and x86-64; every tool's `--version`
says it is an altered version; one CI script runs it all; a hand-written 65816 program runs in the 65816 runner.

## Units

Each is built, verified and revertible on its own, and committed separately.

### U1: the fork builds, and upstream's suite passes unchanged

- `make` and `make -C test` (sim65, 6502/65C02) on arm64 (here) and on x86-64. No source change expected.
- Record the baseline: what passes, what is skipped, how long it takes. If anything fails on unchanged upstream,
  stop and bring it to the owner. Don't fix upstream's tests.

### U2: the altered-version notice in every tool's banner

- `src/common/version.c`, `GetVersionAsString`: append `(oocc, altered cc65)`, so that `cc65 --version` prints
  e.g. `cc65 V2.19 - Git 5fff3c4 (oocc, altered cc65)`. One place covers cc65, ca65, ld65, ar65, cl65, sim65,
  da65, od65, grc65 and chrcvt65. The buffer grows from 60 to 96.
- The same string is written into generated output: the comment at the top of cc65's `.s` files and its
  `.fopt compiler` line, ca65's translator option in every `.o` (shown by `od65`), ca65 listings, da65's header,
  co65's and sp65's output, and the option in ld65's o65 header. None of upstream's tests compares it.
- `VER_MAJOR`/`VER_MINOR` stay upstream's: `__CC65__` and the `.version` value don't change, so upstream's
  sources and tests see the same numbers.
- Guard: the CI script runs each built tool with `--version` and fails if a tool doesn't say `oocc`. It also
  fails if it found no tools at all: zero examined counts as a failure. That the check can fail is clear from
  reading it, so no mutant is needed.

### U3: the CI script

- `ci/check.sh`: build, then upstream's `make -C test`, then U2's banner check, then U4's runner self-test. It
  prints the architecture and exits non-zero on the first failure. It does what CI does, so it runs anywhere:
  here, on an x86-64 host, or later under Gitea Actions.
- Upstream's `.github/workflows` stay as they are: untouched, they keep upstream merges clean.

### U4: the 65816 runner on ooe-6502's test API

- `util/run816/`: a C++ program built with CMake against ooe-6502's `components/test_api`, **pinned** at a
  specific ooe-6502 commit (test API 0.10.0) whose sha is recorded in the CMake file. Located through an
  `OOE6502_DIR` path; not vendored.
- It starts from S1's `run816.cpp` (oodos `feat/s1-toolchain`, `test/s1/`), but serves cc65's test suite rather
  than the OOFS trial. Usage: `run816 IMAGE` loads a flat binary, runs it, and exits with the program's exit code
  and the program's output on stdout, as sim65 does. The exit path, the output port and the load address are
  defined in U4's notes. Whether the image runs on a minimal bare-65816 machine file (`Rig::load(machine)`,
  favoured: it boots faster and depends on nothing) or on the oo2 kit is decided at the start of U4, by reading
  the API.
- The guard is a hand-written ca65 test program: native mode, `REP #$30`, a JSL/RTL into a second bank, a
  stack-relative load, then output and an exit code. It must pass in the runner. A copy with the exit code
  changed must fail; that is the negative test.

## Progress

**U1: passed, 2026-12-04.** Upstream's Linux CI steps from `build-on-pull-request.yml` ran unchanged at 9649ff542:
`checkstyle`, `sorted`, `bin` with `-Werror`, `src test`, `util`, `lib` (41 libraries), `checksp`, `test`
("validation suite successful"), and the `samples` and `targettest` platform builds. Left out: `doc` (needs
linuxdoc tools) and the mingw cross-build.

- arm64 (this primate, gcc 14.2.0): passed when run from a `git archive` export on local disk. Run in the
  worktree, `checkstyle`'s `noexec.sh` failed on every file: `~/workspace` is a Docker Desktop `fakeowner`
  mount, where `test -x` is true even for a mode-644 file. That is the mount's fault, not upstream's, and U3's
  script must run from an export.
- x86-64 (intel-nuc, gcc 14.2.0): passed, run from an export on that host's own disk.

**U2: done** (16d2dcd1a). Every tool's banner, and every file the tools stamp, reads e.g. `cc65 V2.19 - Git
208822b91 (oocc, altered cc65)`. `ci/check-banner.sh` fails all 12 of U1's unaltered tools, and fails on an empty
directory.

**U3: passed on both, 2026-12-04, at 1d776f252.** `ci/check.sh` on arm64 (49 s, -j16) and `ci/remote.sh
jhunt@intel-nuc.tworivers` on x86-64 (~4 min, -j4): every upstream step, then the banner check, with the banners
naming 1d776f252.

**U4: written, 2026-12-04.** `util/run816/run816.cpp` runs a flat image on a bare 65816 that the runner
generates itself: no OO-2 kit, no data files. The machine has RAM at $0000-$EFFF and in banks 1-15, an ACIA at
$F000, and a 256-byte ROM at $FF00. The ROM goes native with 16-bit registers, D = 0, DBR = 0 and S = $EFFF,
turns the ACIA on, calls the image by JSL at $010000 (`--load`), and runs STP when the image returns. Every
interrupt, BRK and COP goes to a second STP, which the runner reports as a trap. Output: bytes written to
$00F000 go to stdout. Exit codes as sim65's: the low byte of A; 254 past `-x` cycles; 255 for a trap or any
other failure. ooe-6502 is pinned at 76a750d (`util/run816/ooe-6502.pin`, test API 0.10.0) and built once per
pin by `ci/run816.sh`, from Gitea, only its `emu_test_api` target.

- Self-test (`ci/check-run816.sh`, assembled by this branch's ca65 and ld65): prints its line and exits 42. Its
  `-D WRONG` build exits 43 and is rejected on every run, so the check is seen to fail each time it runs.
- Tried once by hand, not kept as tests: a BRK gives 255 (S = $EFF8: 3 bytes from the JSL, 4 from the BRK); a
  spin with `-x 100000` gives 254; a missing image gives 255.

**Review, round 1 (2026-12-04): nine findings, all dispositioned by the owner ("as recommended").**

- Fixed: F2, the image rules now require 8-bit output stores, since a 16-bit `STA $F000` also writes $F001 and
  resets the ACIA. F3, an STP in a slice's last cycles counted as a timeout; the runner now asks the session
  whether the CPU stopped, and the self-test runs with `-x` set to exactly its own cycles (seen failing on the
  old build: 254 at 1000 cycles). F4, `-x` and `--load` are parsed strictly, and `-x 0` is no limit, as in
  sim65. F5, the self-test checks the trap (255) and timeout (254) paths. F7, `remote.sh`'s header states
  that the remote clones ooe-6502. F8, `RETURN_STP` is now a `static_assert` on the ROM's offsets, and the
  trap test checks the one PC it can be.
- Accepted as risk, F6: two CI runs building the same pin's cache on one host at once can break each other. CI
  runs one at a time per host.
- The gate after the fixes passed at c2940b6b9 on arm64 and on x86-64 (intel-nuc). No second review round:
  every fix was checked directly, and the F3 guard was seen failing on the pre-fix build.

**Carried forward from the review, for later stages:**

- F1 (C1(e)): run816 can't yet run the whole of `test/val` and `test/ref`. Ten tests (`test_fgets`,
  `test_fseek`, `test_fread`, `test_fputs`, `test_fputc`, `test_rewind`, `cf`, `wf1`, `yacc`, `val/remove`)
  need host file I/O, which sim65 gives through its paravirtual calls. stdout and stderr also share one
  channel. Before C1(e), run816 needs a host-I/O interface (open, read, write, close, remove, and stderr
  separate from stdout), and the 65816 libc's low-level I/O needs to call it.
- F9 (C2, crt0): an image is loaded into banks 1-15, but v1's model keeps data in bank 0, the data bank. crt0
  must copy initialised data into bank 0 and clear the BSS there before `main`. Under run816, bank 0's RAM is
  $0000-$EFFF, less the stack below $EFFF.

## Risks

- The x86-64 run is on intel-nuc (`jhunt@intel-nuc.tworivers`, x86_64, passwordless sudo, Docker 29.10.1, gcc,
  make and git). Run it directly on that host, or in a container there.
- `make -C test` is slow. Run it once per unit at most, with one gate at the end of the branch.
- ooe-6502 moves on. The runner pins a sha, and moving the pin is a deliberate change.

## Out of scope

Any 65816 code generation (C1), the calling-convention document (written before C1(a) and reviewed as an
interface), the `oo2` target (C2), and setting up the GitHub mirror (the owner's job).

## Questions for the owner (2026-12-04) and answers

Asked at intake:

1. Tool names: keep `cc65`/`ca65`/`ld65`, with the banner saying oocc? Recommended: keep.
2. Offer the back end upstream? Recommended: decide after C2.
3. Stack: hardware stack with stack-relative addressing? Recommended: yes, confirmed by a measurement in C1(a).
4. Public or private on Gitea; GitHub's mirror?
5. Split C1 into (a) calling convention and stack frame, (b) 16-bit expressions, (c) 32-bit and runtime
   helpers, (d) function pointers and switch, (e) the full test/val and test/ref; the convention reviewed as an
   interface first? Recommended: yes.
6. Disable `upstream`'s push URL? Recommended: yes. Done: `no_push`.

**The owner, verbatim:** "as recommended, 4 = public. and I'll setup the sync to github later."

Open for this plan:

7. The x86-64 run: on which host? Recommended: an amd64 container through Docker on this machine, unless there is
   an x86-64 build host you'd rather use.
8. U2's banner wording `(oocc, altered cc65)`? Recommended: yes.

**The owner, verbatim (7):** "oocc has always been public. run x86-64 builds on intel-nuc, you have full
passwordless sudo there as the  user jhunt, it has docker as well so you can use a container on the intel-nuc as
well." (Correction: the intake answer "4 = public" described the repo as it already was. Nothing to change.)

Question 8 was asked again with the places the string appears (U2): change it in `GetVersionAsString()`, so it
reaches both the banners and the generated output?

**The owner, verbatim (8):** "as recommended"

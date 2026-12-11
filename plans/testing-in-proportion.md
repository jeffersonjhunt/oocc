# Testing in proportion: `ci/check.sh changed` — plan

The owner, 2026-12-08: "apply the testing rule now". It is their rule for every One Off project, written in oodos's
AGENTS.md ("Testing: in proportion to the change", oodos 62385b0 on feat/check-changed). It replaces the earlier
"revisit testing after 1.0". Tier `undeployed`, class `behaviour` (CI tooling). One branch (`ci/changed`).

## Today

`ci/check.sh` runs everything for every branch, and builders run it on arm64 and then on the x86-64 build host: about 4.5
and 5.5 minutes, serially. A round of review fixes runs it again, and so does a merge of main into the branch. In
the last two units that was about half the build time.

What it runs:
- upstream's steps: checkstyle, bin with `-Werror`, src tests, util, the 6502 libraries, checksp, `make test` on
  sim65, samples and targettest;
- the run816 self-test;
- the native libraries;
- the native suites (run, val, pdclib, ref, misc, large, free, irq, split, diff), in the small model plain and `-O`
  and in the large model plain and `-O`;
- OO-2 (lib, s1);
- OODOS (ld65, run, osh, suites).

## The rule, as it applies here

- **While building:** run the suites the change touches, by name.
- **A branch:** `ci/check.sh changed` once, at its end, on this host (arm64). It is not run per commit, and not
  again after a merge of main, unless what landed chooses the same steps or a conflict was settled by hand in code.
- **A release, or a commit offered to oodos as a pin:** `ci/check.sh` (everything) on both architectures.
- **Main after a merge:** nothing, if the branch's check ran on that main.
- **Content** (a doc, a plan, a comment): no check.
- **New tests** guard behaviour someone could plausibly break. Must-fail runs only where a test guards something
  that matters (a miscompile, a linker or loader rule) and it isn't plain from reading it that it can fail.
- **One check per host at a time.**

## The change

1. **`ci/test-map.txt` and `ci/test_map.py`**, after oodos's.
   - One rule per line: a path pattern, then the steps it chooses. The first match wins.
   - Every tracked path must match a rule. A changed path with no rule fails the check; it never means "nothing to
     run".
   - `test_map.py check` verifies that every tracked path has a rule and every step name exists.
2. **`ci/check.sh changed [BASE]`** (default origin/main, fetched first; `--list` only chooses): runs the steps the
   branch's changed paths choose. The quick ones always run: checkstyle, bin with `-Werror`, the banner check, and
   the run816 self-test when run816 is used. `ci/check.sh` with no argument stays everything.
3. **The steps it can choose**, grouped as check.sh already is:
   - `upstream6502`: the 6502 libraries, `make test`, checksp, samples, targettest, src tests;
   - `native`: the native libraries, and test/oocc's run, val, pdclib, ref, misc, large, free, irq and split, in the
     small model plain and `-O` and in the large model plain and `-O`;
   - `diff`: the differential, both models;
   - `oo2`: test/oo2's lib and s1;
   - `oodos`: test/oodos's ld65, run and osh;
   - `oodos-suites`: test/val and test/ref as OODOS programs;
   - a test folder's own suite, for a change to that suite alone.
4. **The main rules** (the full table goes in the file):

   | Changed path | Runs |
   |---|---|
   | src/cc65's native files (codegen816.c, coptimize816*, the 816 templates, n816_*) | native, diff, oo2, oodos, oodos-suites |
   | src/cc65's shared files (expr.c, symtab.c, …) | all of the above, plus upstream6502 (the 6502 output must stay the same) |
   | src/ca65, src/ld65 (shared), src/common | upstream6502, native, oo2, oodos |
   | src/ld65/o816.c | oodos, oodos-suites |
   | libsrc/native816/ | native, oo2, oodos, oodos-suites |
   | libsrc/ (6502), asminclude/ | upstream6502 |
   | cfg/, include/native816/ | native, oodos |
   | test/oocc/X, test/oodos/X, test/oo2/X | that suite (both models where it has them) |
   | util/run816/ (pins), ci/ | the users of what changed |
   | plans/, doc/, *.md, spec/ | none |
5. **Docs:** BRIEF.md's "How it is tested" states the rule and when each check runs.

## Checks

- `test_map.py check` passes on main's tree, and fails on a path with no rule.
- `select` on a few recorded branches chooses what the table says:
  - o816-layouts: ld65, ca65 and tests;
  - unused-warn: shared src/cc65 files;
  - heapmaxavail: libsrc/native816 only;
  - a plan-only change.
- `ci/check.sh changed` runs once on this branch itself. It changes only ci/ and docs, so it chooses only the quick
  steps.
- The full `ci/check.sh`, once on both hosts, since its steps are reorganised. This is the last full gate before
  the rule's own release cases.

## Questions for the owner

1. **The second architecture.** **Recommended:** x86-64 on the build host runs only for a release or a commit offered to
   oodos as a pin, as oodos's note suggests. Branches run `changed` on arm64 alone. The risk this accepts is a bug
   that shows only on x86-64 (a host-side difference in cc65 itself). Until now those have shown up only as build
   warnings, and `-Werror` on arm64 catches most of them.
2. **The 6502 guard.** **Recommended:** a change to shared compiler, assembler or linker code always runs the 6502
   suites, since "the 6502 output stays the same until the post-1.0 review" is a standing rule. A change to native
   files alone skips them.
3. **The differential test** (diff.sh, random programs, `-O` against plain). **Recommended:** its full seed count,
   for any change to the native code generator or optimiser. It is the check that finds miscompiles nothing else
   does. Every other change skips it.

Say "as recommended", or answer by number. The answers are recorded below, verbatim, before any code.

## The owner's answers (2026-12-08)

"as recommended"

1. x86-64 on the build host runs the full `ci/check.sh` only for a release, or a commit offered to oodos as a pin. A branch runs
   `ci/check.sh changed` on arm64 alone.
2. A change to shared compiler, assembler or linker code always runs the 6502 suites (upstream6502). A change to
   native files alone skips them.
3. The differential test runs at its full seed count for any change to the native code generator or optimiser.
   Every other change skips it.

## Progress

**Built (2026-12-08, b46771c95 on `ci/changed`).**
- `ci/test_map.py` (stdlib only, `python3 -I`), after oodos's `tools/test_map.py` (62385b0):
  - `select [BASE]` compares the working tree, untracked files too, with BASE's merge base; `--commit REV` compares
    REV as committed instead (what check.sh checks), and `--map REV` reads the map and check.sh from REV. It prints
    each changed path with its rule on stderr and `steps NAME...` on stdout. A changed path with no rule exits 1.
  - `check` holds every tracked path, and every untracked one not ignored, to a rule, and every name a rule gives to
    a step of check.sh (`--commit REV`: REV's tree, map and check.sh).
- `ci/check.sh changed [BASE]`: the steps that can be chosen are `when GROUP SUITE COMMAND...` lines, which
  test_map.py reads for the names. Groups: upstream6502, native, diff, oo2, oodos, oodos-suites; suites: run, val,
  pdclib, ref, misc, large, free, irq, split (each in every model it runs in), oo2-lib, oo2-s1, oodos-ld65, oodos-run,
  oodos-osh; and run816. Always: checkstyle, sorted, bin with `-Werror`, the banner, and the map's check. run816 is
  built and self-tested for any native suite, diff or run816; the native libraries for anything but upstream6502 and
  run816. It checks HEAD as committed (it says so, and notes uncommitted changes), and refuses to run in
  ci/remote.sh's copy, which has no history. It prints the paths and what they chose first, and ends
  `=== oocc ci (changed: NAMES) PASSED: SHA on ARCH`. With no argument, the same steps in the same order as before.
- `ci/test-map.txt`, 105 rules over 4,836 paths. The main ones:
  - src/cc65: the 65816-only files are codegen816.[ch] and codeopt816.[ch] (no coptimize816, templates or n816_ files
    exist); they choose native, diff, oo2, oodos, oodos-suites. The rest of src/cc65, codegen.c's dispatch and
    codeopt.c included, is shared: the same plus upstream6502 (answers 2 and 3).
  - src/ld65/o816.[ch]: oodos, oodos-suites. src/ld65, src/ca65, src/common, src/ar65, src/Makefile, the top Makefile:
    upstream6502, native, oo2, oodos. src/cl65: upstream6502, oodos; src/od65: upstream6502, split, oo2-s1; the other
    tools: upstream6502. The Windows project files: none.
  - libsrc/native816: oodos/ chooses oodos, oodos-suites; oo2/ and oo2*.cfg oo2, split; free/ free; native*.cfg
    native, diff; the rest native, oo2, oodos, oodos-suites. libsrc's 6502 folders and asminc: upstream6502
    (asminc/oocc816.inc, which no test uses: none).
  - include/native816: native, oo2, oodos (oodos.h: oodos); include/: upstream6502 and those; cfg/oodos.cfg: oodos,
    oodos-suites; cfg/: upstream6502.
  - test/oocc/X, test/oo2/X, test/oodos/X: that suite, plus its other users (test/oocc/lean: run, oo2-lib,
    oodos-run; val.sh and ref.sh also oodos-suites, which reads their skip lists; split.sh also oodos-run).
    upstream's test/val and test/ref: upstream6502, their native suite and oodos-suites; test/misc upstream6502, misc.
  - util/run816: run816, native, diff; the pins: their users (ooe-6502.pin: everything that runs on the emulator).
  - ci/: check.sh, the map and the banner check choose nothing (the quick steps run them); fetch-pin.sh and
    fetch-card.sh their users. plans/, doc/, spec/, *.md: none.
- BRIEF.md's "How it is tested" states the rule.

**Checks.**
- `test_map.py check` passes on the tree (4,836 paths, 105 rules). With an untracked `zz-scratch.txt` it fails:
  `test_map: no rule for zz-scratch.txt`, exit 1 (and `select` too: `no rule in ci/test-map.txt for: zz-scratch.txt`).
  The file was removed.
- `select` on the recorded branches. They are merged, so their merge base with origin/main is their tip and the diff
  is empty; BASE is the merge commit's first parent and `--commit` the branch's tip:
  - origin/feat/o816-layouts (BASE d73653bfb^1): src/ca65/macro.c chose upstream6502, native, oo2, oodos;
    src/ld65/o816.c oodos, oodos-suites; the tests run, oodos-ld65, oodos-run; the docs none.
    `steps native oo2 oodos oodos-ld65 oodos-run oodos-suites run upstream6502`: everything but diff.
  - origin/feat/unused-warn (BASE 7f67a0b7c^1): ten shared src/cc65 files, so
    `steps diff misc native oo2 oodos oodos-suites run upstream6502`: everything.
  - origin/fix/heapmaxavail (BASE 225b0ca42^1): libsrc/native816/oodos/heap.c, which only oodos.lib holds, and
    test/oodos's: `steps oodos oodos-run oodos-suites`. Narrower than the table's "libsrc/native816": the change
    was OODOS's own.
  - da3ca3a5b, this plan alone: `steps` (the quick steps only).
- The full `ci/check.sh`'s steps, by a dry run and by the real run, are the old run's (b1bd3bc9e's gate) line for
  line: 62 `===` lines, the same commands, both models, OODOS_SAMPLE as before.
- `ci/check.sh changed` on this branch: chose none, so checkstyle, sorted, bin and the banner;
  `=== oocc ci (changed: none) PASSED: b46771c95 on aarch64`, 6 s.
- Full `ci/check.sh`, arm64: `=== oocc ci PASSED: b46771c95 on aarch64`, 282 s.
- Full `ci/check.sh` by ci/remote.sh on the x86-64 build host: `=== oocc ci PASSED: b46771c95 on x86_64`, 340 s; its 62 steps
  are the old x86-64 run's, OOCC_OODOS_SAMPLE=4 included.

**The review's fixes (b61a57321).**
- U1: include/native816/oodos.h, include/native816/ and include/ also choose oodos-suites.
- U2: src/ld65/, src/ca65/, src/ar65/ and src/cl65/ also choose oodos-suites; src/common/ chooses src/cc65/'s set,
  diff included. src/Makefile, libsrc/Makefile and the top Makefile, which build those tools and libraries, also
  choose oodos-suites.
- U3: ci/check.sh chooses `full`: check.sh honours it as every step, as with no argument.
- U4: src/od65/ also chooses free.
- U5: catch-alls last in their sections: `test/oocc/` chooses native and diff; `test/oodos/` chooses oodos and
  oodos-suites, with test/oodos/ld65.sh's own files (kinds*, cmp816.py, oodos-mk.cfg, *-o816.cfg) given oodos-ld65
  above it.
- T1: `check` holds each `when` line's group to {upstream6502, native, diff, oo2, oodos, oodos-suites} (run816 is
  not a `when` group: it is a name of its own), and each suite to at least one rule that chooses it.
- T2: select and check read git's paths with `-z`.
- I1: the map's check is the first step in both modes (`=== python3 -I .../ci/test_map.py check --commit HEAD`), so
  the full run has 63 steps: the 62 before, and it.
- I2: noted in the map, above ci/run816.sh's rule.

**Evidence after the fixes.**
- T1, in the worktree, restored after each:
  - `when native run` misspelt `when natve run`: `test_map: ci/check.sh: \`when natve run\`: natve is no group
    (diff native oo2 oodos oodos-suites upstream6502)`, exit 1;
  - test/oocc/pdclib.sh's rule removed: `test_map: ci/check.sh: suite pdclib is chosen by no rule`, exit 1.
- U3: a comment added to ci/check.sh alone, `select HEAD`: `ci/check.sh: full`, `steps full`.
- T2: an untracked `test/oocc/c/zz-é.c` is matched by its name (`run large split`), not git's quoted form.
- `select` again, BASE the merge's first parent:
  - origin/feat/o816-layouts: `steps native oo2 oodos oodos-ld65 oodos-run oodos-suites run upstream6502` (as
    before; src/ca65/macro.c now chooses oodos-suites itself);
  - origin/feat/unused-warn: `steps diff misc native oo2 oodos oodos-suites run upstream6502` (everything);
  - origin/fix/heapmaxavail: `steps oodos oodos-run oodos-suites`;
  - da3ca3a5b (a plan alone): `steps`;
  - b7660e3f2 (<oodos.h> and test/oodos/osh.sh): `steps oodos oodos-osh oodos-suites` (before U1: oodos only).
- `ci/check.sh changed` on this branch, arm64 only (answer 1): chose `full`, since check.sh changed;
  `=== oocc ci (changed: full) PASSED: b61a57321 on aarch64`, 374 s. Its 63 steps are the earlier full run's 62,
  line for line, and the map's check first.

## The review and the owner's answer (2026-12-08)

The adversarial review of ffd761783 found no blocker. Full mode is the same 62 steps, and a failing step fails the
run. It found places where the map under-selects. The owner: "as recommended".

- **U1 (fix):** the header rules (include/native816/oodos.h, include/native816/, include/) also choose
  oodos-suites.
- **U2 (fix):** src/ld65/, src/ca65/, src/common/, src/ar65/ and src/cl65/ also choose oodos-suites. src/common/
  gets src/cc65/'s set, diff included.
- **U3 (fix):** a change to ci/check.sh runs the full check.
- **U4 (fix):** src/od65/ also chooses free.
- **U5 (fix):** catch-alls: `test/oocc/` chooses native and diff; `test/oodos/` chooses oodos and oodos-suites.
- **T1 (fix):** `check` checks each `when` line's group against the fixed set, and that every suite is named by
  some map rule.
- **T2 (fix):** select reads git's paths unquoted (`-z` or core.quotePath=false).
- **I1 (fix):** the map's check runs in both modes.
- **I2 (document):** ci/run816.sh's ooe-6502 build affects oo2 and oodos only on a cold cache, keyed by the pin.

Then this branch's own changed check, which is a full run because check.sh changed, on arm64 only. Merge when it
passes.

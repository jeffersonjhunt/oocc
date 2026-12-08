# Testing in proportion: `ci/check.sh changed` — plan

The owner, 2026-12-08: "apply the testing rule now". It is their rule for every One Off project, written in oodos's
AGENTS.md ("Testing: in proportion to the change", oodos 62385b0 on feat/check-changed). It replaces the earlier
"revisit testing after 1.0". Tier `undeployed`, class `behaviour` (CI tooling). One branch (`ci/changed`).

## Today

`ci/check.sh` runs everything for every branch, and builders run it on arm64 and then on x86-64 on ren: about 4.5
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
2. **`ci/check.sh changed [BASE]`** (default origin/main): runs the steps the branch's changed paths choose. The
   quick ones always run: checkstyle, bin with `-Werror`, the banner check, and the run816 self-test when run816 is
   used. `ci/check.sh` with no argument stays everything.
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

1. **The second architecture.** **Recommended:** x86-64 on ren runs only for a release or a commit offered to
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

1. x86-64 on ren runs the full `ci/check.sh` only for a release, or a commit offered to oodos as a pin. A branch runs
   `ci/check.sh changed` on arm64 alone.
2. A change to shared compiler, assembler or linker code always runs the 6502 suites (upstream6502). A change to
   native files alone skips them.
3. The differential test runs at its full seed count for any change to the native code generator or optimiser.
   Every other change skips it.

# Testing after 1.0: development throughput

Plan, 2026-12-08. The owner asked to revisit testing after 1.0 "to make sure its optimal for developement
throughput". The rule of 2026-12-08 (plans/testing-in-proportion.md, BRIEF.md) has run for the clean fork's six
units, R0-R2 and the clean-up unit. This is what it cost and caught, and what to change.

## Where the time goes

**The checks are no longer the cost.** The full `ci/check.sh` at the release (7640d8ba8) took 3 min 52 s on arm64
and 4 min 58 s on x86-64 (ren). On arm64 the big steps are the OODOS suites (63 s), the OODOS programs under the
harness (41 s), OO-2's S1 trial (22 s, twice), the differential (13 s, then 4 s large); every other step is 1-6 s.
`ci/check.sh changed` ran once per branch, and the branches since 1.0 chose most steps anyway (most touched the
compiler or check.sh), so it saved little time, and cost nothing.

**The cost is around the checks.** From the agents' run times in this session (wall clock, approximate): a
unit's builder ran about 15-45 minutes over its rounds, a review 5-10 minutes, and the branch check about 4 of
those minutes. Each unit took 2-4 owner round trips (plan questions, the builder's questions, review findings, now
and then a corrected fact), and those, not the machines, set the pace.

Most of a builder's time went to **identity guards written afresh each unit**: rebuilding main from `git archive`,
compiling the corpus (6,130-6,174 files, four modes) and the libraries with both trees, building oodos's programs
twice with a scratch copy of oodos and a pin each way, and diffing. Each unit wrote its own scripts for this, and two
had to correct their own comparison (unit 6's tmpfile_s path, R0's library metadata).

**What found real problems:**
- **Reviews:** R0R-1 (a branch between two bank-aligned segments linked silently wrong: major), U3R-3 (`&` of a
  `register` object), U5R-1 (a licence notice lost), U6R-1 (the oodos patch stale), CU-1 (a test that could not
  fail), and doc errors by the dozen in R1's guide (16) and the units' docs. The rename-only units' reviews (4, 6,
  clean-up) found no code bug.
- **Identity guards:** every refactor unit came out identical, and they caught a real slip once (unit 2's free tests
  silently using the 6502 string.h). They are what let a 33,000-line removal merge with confidence.
- **The branch check:** one real catch (unit 3's `six` assertion, a stale test) and one style catch (unit 4's tabs).
- **Owner round trips:** each unit had 2-4: plan questions, the builder's questions, review findings, sometimes a
  corrected fact. Most findings were nits or doc fixes answered "as recommended".

## Questions for the owner

1. **The checks themselves.** **Recommended:** no change. `ci/check.sh changed` per branch and the full check on
   both architectures for a release or pin stay as they are; at about 4 minutes they are not the bottleneck.
2. **One identity script instead of one per unit.** **Recommended:** add `ci/identity.sh <base-ref>`: it builds the
   base from `git archive` (cached by sha under the scratch directory), then compares the libraries, the corpus in
   four modes and test/oocc's assembly, messages and exit codes, and optionally oodos's three programs, with a
   `--map old=new` option for renames; it prints one line per class of difference. Builders of refactor units run it
   instead of writing their own. It is a developer tool, not a gate step.
3. **Reviews for refactors proven identical.** **Recommended:** a unit whose only claim is "no output change", shown
   by `ci/identity.sh` with no unexplained difference, gets no adversarial review (as for content today). A unit that
   changes behaviour, an interface, or what a user sees keeps its one round, and docs about to become the authority
   keep their round against the code (R1's found 16 errors).
4. **Fewer round trips for small findings.** **Recommended:** standing permission, recorded in BRIEF.md: review
   findings that are doc or comment fixes, or nits, are fixed without asking and listed in the report; findings that
   change behaviour, a test's meaning, or what a user sees, and anything disputed, still come to you first. The same
   for a builder's questions whose recommendation is "as planned" (they are reported, not asked).
5. **A step-time summary in the check's output.** **Recommended:** `ci/check.sh` ends with each step's seconds and
   the total, so the next review of testing has numbers without digging through logs.
6. **The second review of a fix.** **Recommended:** as now, only when the fix is to code the review found wrong (as
   R0R-1's was), not for doc or test fixes.

Say "as recommended", or answer by number. The answers are recorded below, verbatim, before any change.

## Answers

The owner, 2026-12-09: "as recommended" (questions 1-6).

Tier `undeployed`, class `behaviour` (CI and developer tooling, plus the working rules). One branch
(plan/testing-review). The work:
- 2: `ci/identity.sh` (new);
- 5: `ci/check.sh` prints each step's seconds and the total at its end;
- 3, 4, 6: BRIEF.md's testing section records the review and round-trip rules;
- 1: nothing.

## Progress

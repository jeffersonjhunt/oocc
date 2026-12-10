# Testing after 1.0: development throughput

Plan, 2026-12-08. The owner asked to revisit testing after 1.0 "to make sure its optimal for developement
throughput". The rule of 2026-12-08 (plans/testing-in-proportion.md, BRIEF.md) has run for the clean fork's six
units, R0-R2 and the clean-up unit. This is what it cost and caught, and what to change.

## Where the time goes

**The checks are no longer the cost.** The full `ci/check.sh` at the release (7640d8ba8) took 3 min 52 s on arm64
and 4 min 58 s on the x86-64 build host. On arm64 the big steps are the OODOS suites (63 s), the OODOS programs under the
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

**Built (624747206), 2026-12-09:**
- `ci/identity.sh BASE [--head] [--map OLD=NEW]... [--oodos PATH [--oodos-ref REF]] [--oofs PATH] [--cache DIR]`:
  the base built from `git archive` in `${TMPDIR:-/tmp}/oocc-identity/<full sha>` (reused; its form is stamped, so a
  change to what it stores builds it again), the working tree (or HEAD) built in a work folder beside it; the checkout
  is never written. Compared: libwrk's .s and .o, lib/'s .cfg, each .lib's member list and members, the library
  build's warnings (sorted, and built with `--output-sync`: under `-j` they interleaved mid-line, a false difference
  seen once in eight runs); the corpus (test/corpus val, ref, misc and test/oocc, 479 sources, each tree's own) in
  small, small -O, large and large -O: assembly, messages, exit codes. Two builds of one tree differ, in objects only,
  in the assembly time (OPT_DATETIME), the files' times and the tree's path in the string pool; the objects are parsed
  and those set aside (with the files' sizes); a .o difference is reported by section. `--map` applies to the base's
  text, strings and file names. `--oodos`: oodos copied by `git archive` (or cp), oofs at its OOFS_PIN, both made
  read-only; oodos's own oocc.sh builds OOFS.BIN, os.lib, ECHO.816 and CTEST.816 with XDG_CACHE_HOME in the work
  folder, where `oocc-identity` (OOCC_PIN=identity) is a link to the base's build, then to this tree's: one path both
  ways, and no third build. ci/test-map.txt: `none`.
- `ci/check.sh`: an EXIT trap prints `=== step times, seconds: <label> <s>, ...; total <s>` (wrapped at 120) before the
  PASSED line, or after a failure with the failing step marked `(failed)`; the runner's build is timed too. The steps,
  their order and the PASSED line are unchanged.
- BRIEF.md's "Testing in proportion" list: identity.sh, and answers 3, 4 and 6; README.md mentions the step times and
  identity.sh.

**Proofs** (arm64, 16 CPUs; base origin/main 0a2af8e64):
- No change: `identity: SAME` (library 1,744 files, corpus 5,650), six runs in a row; `--head` SAME.
- A scratch clone with one line added to g_leave (`AddCodeLine ("nop")`): `DIFFERENT (13 classes)`, e.g. corpus small
  assembly 454 (test/corpus/misc/bug1768.c.s), messages 1 (test/oocc/err/bigfunc.c.msg), libwrk assembly 351,
  objects by section; with `--oodos`, 16 classes plus OOFS.BIN, ECHO.816 and CTEST.816 named.
- A rename in the clone (`_OOCLIB_print_integer` to `_OOCLIB_print_int`, the file too): DIFFERENT (8 classes:
  assembly, strings, member lists, only-in) without `--map`, SAME with it.
- `--oodos ~/workspace/oodos --oodos-ref origin/main` (926ce20; oofs 60b4ca5): SAME, OOFS.BIN 228,407 bytes,
  ECHO.816 8,390, CTEST.816 10,393, warnings.txt empty.
- Errors exit 2: no argument, an unknown ref, `--map` without `=`, a build that fails (its work folder kept).
- Timings: cold (base built) 4.9 s wall (base 2 s, current 2 s); warm 2.5 s; warm with `--oodos` 3.9 s (oodos 1 s).
- `ci/test_map.py check`: 1,668 paths, 102 rules.
- **The check:** `ci/check.sh changed` on arm64 at 624747206 (check.sh changed, so full): "=== oocc ci (changed:
  full) PASSED: 624747206 on aarch64 (08:49:13)", its step times total 248 s (the largest: OODOS suites 66, oodos/run
  50, oo2/s1 large 24, oo2/s1 20, the differential 14).

### The review (2026-12-09) and the owner's dispositions

One round by a fresh read-only reviewer at 91d79e526 (findings: scratchpad/testing-review-rv/findings.json).
check.sh, the test map and BRIEF's wording against answers 3, 4 and 6 were clean. The owner: "as recommended".
- TR-1 (major, real): a SAME covers only cc65 on the corpus and ca65/ar65 on the libraries; ld65 (without
  --oodos), cl65, od65, asminc and other cc65 options are never run, so a change there gives SAME (reproduced: an
  ld65 header-size change, SAME, exit 0). Fix: list the paths changed since BASE and exit 3, "not covered", for
  any outside what was exercised; assemble and link the corpus with each tree's ca65 and ld65; BRIEF says the
  no-review rule needs identity to cover every changed path.
- TR-2 (minor): objects differing only in line numbers read as code changes. Fix: strip line infos, note them.
- TR-3 (minor): --map is substring-wide, maps segment bytes, reports nothing. Fix: whole identifiers, counts and
  names printed, no segment-byte mapping.
- TR-4 (minor): BASE equal to the compared tree gives a hollow SAME. Fix: print the changed-path count; zero is
  "nothing changed", exit 2.
- TR-5 (nit): the cache key includes a hash of the script.
- TR-6 (nit): --oodos-ref defaults to origin/main.
TR-1's fix is to code found wrong, so the fixes get one short second review.

**The fixes (bafa0b55a, 97b0079c0), 2026-12-09:**
- TR-1: identity.sh lists the paths that differ between BASE and the tree compared (`git diff --no-renames`, plus
  untracked files for the working tree) and classes each: covered (read by this run: the dependencies cc65 and ca65
  report, in the libraries' build through wrappers given to `make -C libsrc` as CC65 and CA65, and in the corpus's;
  the corpus sources; src/{cc65,ca65,ld65,ar65,cl65,common}'s .c and .h and the top, src and libsrc Makefiles, all
  built and run; cfg/ files copied into lib/), content (doc/, plans/, spec/, licenses/, LICENSE, *.md: listed as
  "not read, content", not blocking), or not covered (everything else: od65, asminc/ files nothing assembled, test
  scripts, test/oo2 and test/oodos, ci/, the Windows build files). No difference but a path not covered ends
  `identity: NOT COVERED (<n> paths)`, exit 3; a difference is still DIFFERENT, exit 1. Each corpus file in each
  mode is now also assembled (ca65) and linked: ld65 with run816.cfg and oocc.lib (small) or run816-large.cfg and
  oocc-large.lib (large), and in the large model `cl65 -t oodos` (large -O plain, large `--bank-align`), so ld65's
  bin and o816 formats, cl65 and the cfgs are read without --oodos; the images (sha256), messages and exit codes are
  compared (17,368 corpus files compared, from 5,650). BRIEF.md: the no-review rule needs SAME, and NOT COVERED is
  not SAME.
- TR-2: objects are compared with the line info references taken out of segments, imports, exports and assertions
  (ca65's formats parsed); line infos, spans and those references alone differing is a `note:`.
- TR-3: `--map` matches whole identifiers, allowing leading underscores (cc65's assembler name for a C name has one
  more: whole-identifier matching missed `__OOCLIB_print_integer` at first); `O*=N*` maps a prefix. It never maps
  segment bytes, and each map prints its replacements and the names it touched.
- TR-4: the changed-path count is printed first; none is `identity: nothing changed`, exit 2.
- TR-5: the base's cache folder is `<sha>-<12 hex of identity.sh's sha256>` (the manual form stamp went).
- TR-6: `--oodos-ref` defaults to origin/main, and the run prints the ref it took.

**The proofs** (scratch clones of 97b0079c0, base its HEAD, each change in the working tree):
- no change: `identity: nothing changed`, exit 2;
- the `nop` in g_leave: DIFFERENT (23 classes: assembly, messages, ld65 and cl65 images and messages, the library);
- o816.c's `Write16 (D->F, HDR_SIZE + 1)` (the review's case): DIFFERENT (2 classes: cl65 -t oodos images, 435 and
  436), without --oodos;
- cl65's --bank-align config oodos-bank.cfg to oodos.cfg: DIFFERENT (3 classes: cl65 images, messages and an exit
  code, large model);
- asminc/oocc816.inc's r0 value: `NOT COVERED (1 paths)`, exit 3;
- a comment line at the top of libsrc/rt816.s: SAME, with notes "line numbers alone differ" (libwrk 1, members 6);
  a `nop` before its first `rtl`: DIFFERENT (objects in segments, exports; the linked images);
- the `_OOCLIB_print_integer` rename: without --map DIFFERENT (8 classes); with it SAME, "49 replacements, 2 names:
  _OOCLIB_print_integer __OOCLIB_print_integer", README.md listed as content; with `--oodos ~/workspace/oodos` (now
  origin/main by default) SAME, oodos 4 files.
- Timings: cold 9.6 s (base 4, current 4, compare 1), warm 5-8 s (with --oodos 6.7 s); the corpus's assembly and
  links added about 2-4 s a tree (cold 4.9 s and warm 2.5 s before).
- **The check:** `ci/check.sh changed` on arm64 at 97b0079c0 (full): "=== oocc ci (changed: full) PASSED: 97b0079c0
  on aarch64 (09:14:25)", step times total 229 s.

### The second review (2026-12-09) and the owner's dispositions

A short second round at a4bc76766 (findings: scratchpad/testing-review-rv2/findings.json), on the fixes alone.
The owner: "as recommended".
- TR2-1 (major, real, revision of TR-1): a tool's source or a Makefile counts as covered because the tool was
  built and run, not because the changed code ran (reproduced: ld65's map-file heading "Modules list:" to "Module
  list:" gives SAME, exit 0; map and label files are read by three suites). Fix: build the current tree's tools
  with `gcc --coverage`; a changed hunk is covered only if its lines ran, and hunks that did not make the result
  NOT COVERED; print each covered path with how it was covered. If coverage adds more than about a minute, back to
  the owner first.
- TR2-2 (minor): content is only *.md, licenses/ and LICENSE (doc/Makefile is not content).
- TR2-3 (nit): strip() checks it read each section exactly, else the raw section is compared.
- TR2-4 (nit): the script unsets OOCC_HOME, OOCC_LIB, OOCC_OBJ, OOCC_CFG, OOCC_INC, OOCC_ASMINC, PREFIX, DESTDIR.

**The second review's fixes (66ce1ac36, 66220cf8a, a3af5e24b), 2026-12-09:**
- TR2-1: a tool's source (src/**/*.c, .h) is covered only where its changed lines ran. The current tree's tools are
  built by gcc `--coverage -O0` and used for every output (the base's are built as usual, so any effect of the
  instrumentation would be a difference: none, below); gcov reads what ran. The base's tools are compiled a second
  time with `--coverage` (never run) for which of its lines hold code. A hunk (`git diff -U0`) is covered if a new
  line of it ran; if no line of it holds code on either side (a declaration, a brace) and the function around it ran;
  or if it differs only in comments and white space (each side with its comments blanked and white space collapsed).
  Otherwise not covered, listed by file:line: code that didn't run, lines that held code and now hold none (a
  deletion, `if (DebugInfo && 0)`), anything at file scope (a table, macro, type), a new file nothing ran.
  src/Makefile and libsrc/Makefile: the build is now `make -C src bin` and `make -C libsrc all` (what make bin and
  make lib run) with `--trace`; a hunk is covered in a rule whose recipe ran, or in a define an `$(eval $(call ...))`
  of which ran (followed into the defines it calls), or comments only. The top Makefile is never covered. Each
  covered path prints its reason (`ran: hunks n/n (ran, in a function that ran, comments only)`, `read as input`).
- TR2-2: content is *.md, licenses/ and LICENSE only.
- TR2-3: a stripped object section must be read to its exact end; if not (or the parse runs past it), the whole
  section is compared, line numbers and all.
- TR2-4: OOCC_HOME, OOCC_LIB, OOCC_OBJ, OOCC_CFG, OOCC_INC, OOCC_ASMINC, PREFIX and DESTDIR are unset at the top.
- BRIEF.md: a tool's source is covered only where its changed lines ran.

**Proofs** (scratch clones of 66220cf8a, whose identity.sh is the final one; base its HEAD; working-tree changes):
- no change: nothing changed, exit 2;
- the g_leave `nop`: DIFFERENT (23 classes), codegen.c "ran: hunks 1/1";
- o816.c line 843: DIFFERENT (2 classes, cl65 -t oodos images), "ran: hunks 1/1";
- ld65 mapfile.c "Modules list:" to "Module list:": NOT COVERED, src/ld65/mapfile.c:74;
- function.c `if (DebugInfo && 0)`: NOT COVERED, src/cc65/function.c:349 (the line held code in the base, none now);
- doc/Makefile's INSTALL: NOT COVERED ("not read");
- two comments added around a line in codegen.c: SAME, "comments only 1": the coverage-built tools' 19,112 outputs
  equal the normally built base's;
- a comment line at the top of libsrc/rt816.s: SAME, read as input, the line-number notes (libwrk 1, members 6);
- the `_OOCLIB_print_integer` rename with --map: SAME (five paths read as input, README.md content, 49
  replacements); with --oodos too: SAME, oodos 4 files;
- also: libsrc/Makefile's `mkdir -p` recipe changed, SAME, "ran"; src/Makefile -O3 to -O2, NOT COVERED
  (src/Makefile:81, a variable); an untracked header nothing includes, NOT COVERED.
- Timings: cold 12.2 s (base 5, current 6), warm 7.5-8 s, with --oodos 9.4 s; before the coverage, 9.6 s cold and
  5-8 s warm: gcov adds about 2-3 s.
- **The check:** `ci/check.sh changed` on arm64 at a3af5e24b (full): "=== oocc ci (changed: full) PASSED: a3af5e24b
  on aarch64 (09:52:35)", step times total 226 s.

### Simplified (the owner, 2026-12-09)

After the second round's fixes my own check found one more false SAME (TR3-1: white space inside a string
literal passed as a comment-only change). The owner: "Why is this even an issue. You have git just ask it for a
list of changed files an assume those changed files are in scope for testing. You are overcomplicating this whole
process." Then, to the proposal below: "do that".

- identity.sh compares outputs and reports: it prints `git diff --name-only` (plus untracked files) and SAME or
  DIFFERENT. Removed: gcov, hunk and comment analysis, Makefile tracing, the covered/content/not-covered classes and
  exit 3. Kept: the corpus link, line-number stripping, whole-name --map with counts, "nothing changed", the
  cache key, the environment cleared.
- The review rule works from git's list: a refactor skips review when identity says SAME and every changed file is
  under src/cc65, src/ca65, src/ar65, libsrc or include; any other changed file keeps the one round.
- The step times and the other BRIEF rules stay. No further review round; one `ci/check.sh changed`, then merge on
  the owner's word.

**Simplified (0480a1fc2), 2026-12-09:** identity.sh went from 805 lines to 566: the gcov builds, the hunk, comment
and Makefile analysis, the coverage classes and exit 3, and the dependency capture went; both trees are built by
plain make bin and make lib. It prints the changed files (`git diff --name-only --no-renames BASE`, and untracked
files; BASE..HEAD with --head) before the verdict: SAME 0, DIFFERENT 1, an error or nothing changed 2. BRIEF.md's
review rule and README.md follow the ruling above. Proofs (a scratch clone, base its HEAD): no change, nothing
changed (exit 2); the g_leave `nop`, DIFFERENT (23 classes); o816.c line 843, DIFFERENT (2 classes: cl65 -t oodos
images); the `_OOCLIB_print_integer` rename with --map, SAME, its six files listed, 49 replacements. Timings: cold
12.8 s (base 6, current 6), warm 6.8-7.4 s. **The check:** "=== oocc ci (changed: full) PASSED: 0480a1fc2 on aarch64
(10:39:22)", step times total 252 s.

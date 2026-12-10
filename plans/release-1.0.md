# oocc 1.0.0: the release

Plan, 2026-12-08. The clean fork's six units are merged (main 6c443de53). This plan takes main to oocc 1.0.0: a
version, notes, a tag and a user guide. The release is the tag and the source: no binaries (the owner, below). Nothing new goes into the compiler for 1.0.

## What 1.0 is

- The native 65816 toolchain: cc65, ca65, ld65, ar65, cl65 and od65, oocc's own version (0.9.0 today).
- C for the 65816 in the small and large data models; targets `none` (run816, or a config of your own) and `oodos`.
- OOCLib (the hosted library for OODOS programs), the freestanding library, and the run816 runner.
- Not in 1.0 (BRIEF.md, "Not in v1"): floating point (stage CF), far data pointers beyond the large model.

## The steps

1. **R1, the user guide** (question 4): on a branch, then reviewed against the tools, then merged.
2. **R2, the release commit**, on a branch:
   - the version becomes 1.0.0 (`src/common/version.c`; `__OOCC__` becomes 0x1000; doc/cc65.sgml and
     samples/checkversion.c follow, as in unit 1);
   - `doc/release/1.0.0.md`, the release notes (question 5);
   - `doc/release/PROCEDURE.md`, how a release is made (question 7), replacing upstream's dropped HOWTO-Release.md;
   - doc/release/oodos-1.0-names.patch removed from the repository (the owner, below): the notes carry the renames;
   - the fresh-tree `make -j8 bin lib util` failure fixed (question 8);
   - BRIEF.md brought up to date for 1.0 (its stage table and the superseded 6502 paragraph).
3. **The release check** on R2's final commit: the full `ci/check.sh` on arm64 here and `ci/remote.sh` on the x86-64 build host
   (x86-64), one host at a time each, under the gate locks. This is the one place the testing rule asks for both.
4. **Merge R2** on the owner's word, then **tag** the merge commit (question 3) and push the tag to Gitea.
5. **oodos is told** through the owner: the tag and the notes, for its one pin move.

## The facts

- The tools find their files from the binary's own place: `AddSubSearchPathFromBin` (src/common/searchpath.c)
  takes the parent of the `bin` folder the tool runs from. So an archive holding `bin/`, `include/`, `asminc/`,
  `lib/` and `cfg/` side by side works wherever it is unpacked, with no OOCC_HOME and no install step.
- `make install PREFIX=...` installs to `$PREFIX/bin` and `$PREFIX/share/oocc` (unit 5's review checked it).
- Release binaries go to `s3://assets.oneoffendeavors.com/` under a plain path, never as Gitea release assets, with
  a `.sha256` beside each, fetched back over HTTPS and checked. Uploading is publishing: the owner's word first.
- The build hosts: arm64 here; x86-64 on a remote build host (24 CPUs), which `ci/remote.sh` already uses.
- Upstream's V2.x tags stay in the repository (clean fork, answer 1).
- UPSTREAM-BUGS.md has no open native entry: every row's native column says "right", with its test.
- Accepted, not blocking: follow-ups F3 and F4 (r0 stage), J4, M1 (the unused-set warning doesn't see a
  parenthesised assignment). After 1.0: one small unit for the internal `n816_`/`...816` names and unit 3's four
  inert pragmas (clean fork, units 5 and 6).
- Docs today: doc/getting-started.md and doc/oodos.md in markdown; the manuals (cc65, ca65, ld65, cl65, ar65, od65,
  coding, cpus, cc65-intern, index) in linuxdoc .sgml, updated for oocc's names in units 1-6 but still upstream's
  structure. Unit 5's answer 2: "Converting the rest belongs to the 1.0 user guide."

## Questions for the owner

1. **Which binaries.** **Recommended:** Linux arm64 and Linux x86-64, built on our two hosts, plus a source archive.
   No macOS or Windows builds for 1.0 (the code builds there as cc65 did, but we test neither).
2. **The archive and its place in S3.** **Recommended:** `oocc-1.0.0-linux-arm64.tar.gz`,
   `oocc-1.0.0-linux-x86_64.tar.gz` and `oocc-1.0.0-src.tar.gz`, each with a `.sha256`, under
   `s3://assets.oneoffendeavors.com/oocc/1.0.0/`. Each binary archive unpacks to `oocc-1.0.0/` with `bin/`,
   `include/`, `asminc/`, `lib/`, `cfg/`, `doc/` (markdown and the licences), so it runs from wherever it is unpacked.
   The binaries are built on each host from the tag and link only against the C library (glibc).
3. **The tag.** **Recommended:** `oocc-1.0.0`, annotated, on the merge commit of R2. A plain `v1.0.0` would sit
   beside upstream's `V2.19` and read as an older cc65.
4. **The user guide.** **Recommended:** for 1.0, the manuals become markdown, cut to what oocc supports, and the
   .sgml and its linuxdoc build go:
   - `doc/guide/`: getting started (exists), the compiler, the assembler, the linker and its configs, cl65,
     ar65/od65, OOCLib, the memory models and ABI (pointing at the spec), oodos programs (doc/oodos.md);
   - each option and directive described is one the tools accept, checked against `--help` and the tables by the
     review, as for an interface reference;
   - cc65-intern, coding and cpus are folded in or dropped where they describe the 6502.
   The alternative is 1.0 with the .sgml as it is and getting-started.md alone; the conversion after.
5. **The release notes** (`doc/release/1.0.0.md`). **Recommended:** what oocc is and where it came from (with the
   licences); what 1.0 supports; what is gone from cc65 (the 6502 compiler and targets, the other CPUs, o65/xex,
   the tools); the rename tables from clean-fork units 5 and 6; the oodos patch; the known limits (no floating
   point, no far pointers beyond the large model; accepted follow-ups); how to verify a download (sha256).
6. **The version after the tag.** **Recommended:** main stays at 1.0.0 until the next release commit sets the next
   version; the banner's `Git <sha>` tells builds apart. No `-dev` suffix.
7. **The release procedure** (`doc/release/PROCEDURE.md`). **Recommended:** the steps above as a checklist: the
   version, the notes, the full check on both architectures, the merge and tag, the archives built from the tag,
   the sha256, S3 upload on the owner's word, the fetch-back check, telling oodos.
8. **The fresh-tree build.** `make -j8 bin lib util` fails in a fresh tree, because `lib` starts before cc65 exists.
   Anyone building 1.0 from source hits it. **Recommended:** fix it in R2 (the top-level Makefile makes `lib`
   depend on `bin`), with the release check covering it.
9. **The order.** **Recommended:** R1 (the guide), then R2 (the release commit), then the check, merge, tag and
   binaries. If question 4 is answered "after", R1 shrinks to nothing and R2 starts now.

Say "as recommended", or answer by number. The answers are recorded below, verbatim, before any work.

## The owner's answers (2026-12-08)

The owner asked: "why would you upload binaries to s3? what is the oodos patch?" The corrected facts: the S3 rule
(2026-12-05) was made for the OO platform's binaries (cards, images, OODOS); oodos builds oocc from source at its
pinned commit (oocc.sh), and no one is known to wait on a prebuilt toolchain. The patch is oodos's own build change
for the new names, which oodos did not ask for (it asked for the renames in the 1.0 notes) and which goes stale as
oodos's main moves. Revised: no binaries; the patch leaves the repository.

"as revised"
- Questions 1 and 2: no binaries and no S3 upload for 1.0. The release is the tag, the notes and the source; the
  getting-started page says how to build. Binaries can be added later if someone needs them.
- doc/release/oodos-1.0-names.patch is removed from the repository in R2. The release notes carry the rename
  tables. The patch is kept outside the repository, for the owner to pass on if oodos wants it.
- Questions 3-9, then: "as recommended" (with plans/o816-bank-relocs.md's questions). 3 the tag is `oocc-1.0.0`,
  annotated, on R2's merge commit; 4 the manuals become markdown for 1.0, cut to what oocc supports, every option
  checked against the tools, and the .sgml and its linuxdoc build go (R1); 5 the release notes as listed; 6 main
  stays at 1.0.0 until the next release commit, no -dev suffix; 7 doc/release/PROCEDURE.md, the steps as a
  checklist, without binaries or S3; 8 the fresh-tree build fixed in R2; 9 the order R0 (plans/o816-bank-relocs.md),
  R1 (the guide), then R2, the release check on both architectures, the merge and the tag.

## Progress, R1

The user guide (branch docs/user-guide), as answer 4 has it. `doc/guide/` holds:

- `README.md`, the index: it links doc/getting-started.md and doc/oodos.md (unchanged) and spec/, and lists the pages;
- `cc65.md`: every option, the target and data models, `--code-bank-limit`, the warnings, the predefined macros,
  the pragmas (the inert and the refused ones named), the extensions, inline assembly and the compiler's limits;
- `ca65.md`: every option, the CPUs it keeps (6502, 65C02, W65C02, 65816, from cpus.sgml), syntax, expressions,
  symbols, scopes, every directive (with `.IFNCONST`, which was missing), the two macro packages oocc ships, and
  the predefined symbols;
- `ld65.md`: every option, the search paths, the config syntax (MEMORY, SEGMENTS, FILES, FORMATS with bin and o816,
  FEATURES, SYMBOLS), bank-aligned o816 segments (from R0), and the configs oocc ships;
- `cl65.md` (with R0's `--bank-align`) and `ar65-od65.md`;
- `abi.md`, a summary of spec/abi-65816.md, and `ooclib.md`, the libraries, pointing at OOCLib's README.

Dropped: the 6502 compiler and its options and register variables, the removed targets, CPUs and tools, o65 and
xex, the TASS port and the 6502-machine examples, `.FORCEWORD` (unsupported by ca65) and cc65-intern's 6502
internals; coding.sgml's advice that still holds went into cc65.md's "Writing C for the 65816". The ten .sgml
files, header.html, doc.css and doc.png are removed, with doc/Makefile's linuxdoc rules, the top Makefile's
`doc`, `html` and `info` targets, the /html/ and /info/ ignores and ci/style's .sgml patterns. `make install` now
copies getting-started.md, oodos.md and guide/ to `share/doc/oocc` (doc/'s layout kept); `make zip` adds them.

Verified: a checklist of 553 items, each found in the built tool or its source table: 226 options (225 by the
tools' `--help` or main.c, `--bank-align` on R0's branch), 6 ar65 operations, 166 ca65 directives and pseudo
functions (scanner.c's table), 19 features, 6 CPU names and 18 symbols (assembled), 31 config attributes, 1 value
and 8 blocks (config.c's tables), 6 configs (`oodos-bank.cfg` on R0's branch), 26 macros (cc65 `-E -dP`) and
`__STDC__`'s absence, 21 pragmas (7 inert), 16 warnings (`--list-warnings`) and 2 targets. It found two errors in
the drafts, fixed: ld65 has no `--verbose`, and the upstream `.CAP` example named a CPU_HAS_BRA that doesn't exist.
Every command example was run (20 commands, all exit 0; the step-by-step build is byte for byte cl65's).

=== oocc ci (changed: asm native oo2 oodos oodos-suites) PASSED: 071ba004a on aarch64 (18:52:25)

### R1: the review and the owner's answers (2026-12-08)

The owner: "R1 as recommended", for the review's 16 findings and the builder's 8 questions. R0 (f7c12c64b) was
merged in first; doc/cl65.sgml's modify/delete went as a delete (`--bank-align` is in doc/guide/cl65.md).

- R1R-1, fixed: `main` must return `int` in c89 and c99; `--standard cc65` accepts another type.
- R1R-2, fixed (doc only): cc65 `-t oodos` selects the large model unless a later `--data-model small` overrides it;
  cl65 `-t oodos` is always large. Making cc65 refuse goes to the small unit after 1.0.
- R1R-3, fixed (doc only): cl65.md lists only `--memory-model` (cl65 reads `-mm` as `-m`). Fixing `-mm` goes after
  1.0. Checking it found that ca65 `-mm far` refuses the compiler's code (a range error at its first `jmp`), so
  `cl65 --memory-model far` fails too: cl65.md and cc65.md say so and give `-Wc -mm,far` (question 9).
- R1R-4, fixed: ca65 `-mm` takes `near` or `far`; `huge` is refused.
- R1R-5, fixed: ld65 `-v` reports each file, memory area and segment as it is written.
- R1R-6, fixed: the 32 KB limit is on a local's (or `-Cl` static local's) initializer, not a static object.
- R1R-7, fixed: bit-fields up to `long`'s size, and of enum types, in every mode.
- R1R-8, fixed: the condes directives no longer say the startup code calls the tables, nor warn of the library's.
- R1R-9, fixed (question 8): `make install` also installs README.md, spec/abi-65816.md, spec/run816-hostio.md,
  libsrc/ooclib/README.md and licenses/, all in the source tree's layout under share/doc/oocc. A scratch DESTDIR
  install: the installed guide, getting-started and oodos.md have 47 relative links, 0 dead.
- R1R-10, fixed: `#pragma codesize` is listed as accepted and ignored.
- R1R-11, fixed: ca65's CPU `none` (no instructions, data only) is documented.
- R1R-12, fixed: ld65 `-m` and `-vm` say what the map holds.
- R1R-13, fixed: abi.md follows the spec: A, X, Y and C, Z, N, V scratch; the I flag left as the caller had it.
- R1R-14, fixed: cl65 `-d` prints each command it runs.
- R1R-15, fixed: cl65 `--data-model` reaches only the compiler; model-testing assembly needs
  `--asm-define __OOCC_LARGE__=1`.
- R1R-16, fixed: `--version` says `- Git <sha>`, or `- N/A` when built outside a git checkout.

The builder's questions, as recommended:

1. getting-started.md's two .sgml references point at the guide's pages now (this branch, after R0's merge).
2. Style checks for .md: after 1.0; nothing now.
3. The derived-page attribution line stays.
4. The inert pragmas: after 1.0; the guide names them (`codesize` added, R1R-10), each checked to be accepted.
5. `--check-stack` and `wrapped-call`: after 1.0; the guide says each is refused, as checked.
6. The `--help` lines for od65 `--dump-scopes` and cl65 `-j`: R2.
7. ca65's `addrsize` feature stays undocumented.
8. As R1R-9.

After the fixes: the checklist holds 553 items, 0 failing (225 options, cl65 `-mm` dropped and `--bank-align` now
checked against this build; 8 inert pragmas); every command example was run again (23, all exit 0).

=== oocc ci (changed: asm native oo2 oodos oodos-suites) PASSED: f38a8d4a0 on aarch64 (19:38:46)

### R1's open points (the owner, 2026-12-08)

"merge R1, 1 and 2 as recommended". R1 merged (d5ef9c8cc).
1. `--memory-model far` fails (cl65 passes it to ca65 too, and `ca65 -mm far` refuses the compiler's own
   `jmp` to a local label: "Range error (Address size 3 does not match fragment size 2)"; reproduced). In R2, cl65
   passes `--memory-model` to the compiler only, with one test that a `far` build links. Whether the option should
   exist at all goes to the small unit after 1.0.
2. The installed README.md's dead links: R2 installs the top-level LICENSE as well; the other four (BRIEF.md,
   doc/style.md, two plans) are developer material and accepted.

## Progress, R2

The release commit (branch release/1.0.0, off main d5ef9c8cc and the plan's 2d37ddbf6). Each step its own commit:

- `da875cc09` **the version 1.0.0**: src/common/version.c (1, 0, 0; `__OOCC__` and `.VERSION` 0x1000, checked:
  `cc65 -E` gives 4096), ci/check-banner.sh, README, BRIEF, and the guide's cc65 and ca65 pages. No test pinned the
  number; samples/ is gone. The grep for 0.9.0, 0x0900 and 2304 outside plans/ finds only version.c's comment that
  explains the encoding, and unrelated corpus values.
- `32a24046a` **R1's open point 1**: cl65 gives `--memory-model` to the compiler alone (`-mm` isn't cl65's spelling:
  it reads as `-m`, R1R-3). test/oocc/run.sh builds ret42.c by `cl65 --memory-model far` and runs it (exit 42): 75
  tests; with the old cl65 it fails with ca65's range error. cl65.md and cc65.md say so.
- `62666ab36` **R1's question 6**: od65 `--help` lists `--dump-scopes`, cl65's `-j`. cl65's help also lost its
  `-mm model` line, which was wrong (R1R-3: a map file named "m"); question 1 below.
- `e6f374c4c` **R1's open point 2**: `make install` and `make zip` take the top-level LICENSE.
- `14a9b3ab4` **question 8**: the top-level `lib` depends on `bin`; getting-started says `make lib` builds bin first.
- `e10253237` doc/release/oodos-1.0-names.patch removed (`git rm`); nothing outside plans/ linked it.
- `392bca83e` **doc/release/1.0.0.md**, the notes, linked from README; `e403bdc5c` **doc/release/PROCEDURE.md**.
- `387ba5f72` install and zip take doc/release/*.md too (README links the notes); the notes don't link
  doc/style.md, which isn't installed.
- `7640d8ba8` **BRIEF.md**: a status paragraph, a Status column in the stage table, the 6502 paragraph as it is now.

**The fresh tree:** before the fix, `make -j8 bin lib util` in a `git archive` tree failed ("No rule to make target
'../bin/cc65'"). At 7640d8ba8, from `git archive HEAD`: `make -j8 bin lib util` and `make -j1 bin lib util` exit 0,
6 tools and lib/'s 12 files each (the six libraries' member lists the same at -j8 and -j1; their bytes differ only
in build times); `make -j8 lib` alone builds the tools first. `util` is a no-op target: util/ holds only run816.

**The installed links:** a scratch DESTDIR install's markdown, 81 relative links, 4 dead: README's BRIEF.md,
doc/style.md, plans/ and plans/clean-fork.md, the accepted four. `make -C doc zip` holds LICENSE and the notes.

**The release check** on 7640d8ba8, one host at a time, under the gate locks:

=== oocc ci PASSED: 7640d8ba8 on aarch64 (19:52:30)

=== oocc ci PASSED: 7640d8ba8 on x86_64 (19:57:32)

### R2: the owner's answers (2026-12-08)

"merge and tag, as recommended"
1. cl65's `-mm` help line stays removed; fixing `-mm` is in the small unit after 1.0.
2. No `util` target: left as it is.
3. README's targets line fixed (`none` and `oodos`; OO-2 images link `oo2.lib` by `oo2.cfg`).
4. src/Makefile's zip no longer writes cc65's GitHub commit URL into oocc.zip.
5. The notes describe J4 (each struct-rvalue temporary keeps its slot for the whole function).
3-5 are content-only edits after the release check (7640d8ba8, both architectures), read before the merge; no new
check, as the testing rule has it. R2 is merged and the merge commit tagged `oocc-1.0.0`.

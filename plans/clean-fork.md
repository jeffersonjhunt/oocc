# oocc as its own fork: away from cc65's and PDCLib's baggage — plan

The owner, 2026-12-08: "we need a plan to migrate away from the cc65. We need a much cleaner fork without all the
baggage of the cc65 and PDCLib. I want to make sure we give them attributions [as esp32-idf-sht4x] did for its
reference projects. Other than that we need to dump things like HOWTO-Release.md version numbers like 2.19, the
banner should just be ours, etc... This is OUR fork, while we need to recognize the original origins we wont be
upstream compatible and we have and will make serious changes to the system as a whole, like dropping unsupported
targets, etc..."

This replaces two standing rules:
- BRIEF.md's "the 6502 targets stay working";
- "the 6502 output stays byte-identical until a review after 1.0".

What stays supported:
- the native 65816 toolchain, `--native816`, in the small and large data models;
- the oo2 and oodos targets, ld65's o816 format, and the freestanding library;
- what oodos and the OO-2 use.

The owner, later the same day: "we should probably update the "native816" as it really has no meaning I know where
"native" came from but it was just an internal reference as we move on its redudant. Also PDCLib should probably
just become OOCLib."

Campaign: several units, each its own branch, check and review, merged in order.

## The facts (an inventory of origin/main 07dbcb6db)

- **Size of the fork.** It changes 601 files, +75,367 lines. 546 files are ours and 55 are upstream files we
  modified. Of git's 12,688 commits, 12,292 are upstream's and 396 are ours, since `5fff3c4c7` "the fork begins".
- **Upstream content we don't use:**

  | Content | Size |
  |---|---|
  | 47 6502 platform libraries | 2,169 files, 145k lines |
  | samples/ and targettest/ | 206 files |
  | cfg/ (91 of 92 files) | |
  | asminc/ (82 of 83 files) | |
  | include/ (127 of 132 upstream headers) | |
  | doc/'s 57 sgml files | 39k lines, never built by ci |
  | sim65, da65, grc65, chrcvt65, sp65, co65, dbginfo | about 40k lines |
  | .github, Travis, HOWTO-Release.md, Contributing.md, Code_of_Conduct.md | |
  | util/'s atari, gamate and zlib | |
  | test/err, test/asm, test/dasm, test/standard*, test/todo | |

- **In the compiler (src/cc65, 85,510 lines), the 6502 back end is about 23,000 lines:**
  - the 6502 optimiser (copt*.c, but coptjmp.c, which the native optimiser shares);
  - codegen.c's 6502 bodies: 75 of 107 functions start `if (Native816) {…; return;}`;
  - stdfunc.c's inlining;
  - the 44 targets' switches.

  codeinfo.c and reginfo.c are tied into the shared code-entry layer, so they need rework, not deletion.
- **ca65 and ld65:**
  - Today oocc's ca65 and ld65 build only 65816 code for oodos. Its 6502 code (OODOS 1.x, GW-BASIC, the 2.x boot)
    uses the system's cc65 2.19, by oodos's answer 9(a).
  - oodos has shown that its 6502 builds come out byte-identical with oocc's tools, so moving them over is an open
    option on their side.
- **PDCLib** (CC0) is imported in libsrc/native816/pdclib: 249 files. 163 .c files are compiled; 72 are present but
  not compiled (floating point, dlmalloc, tzcode, long long and others).
- **Licences:**
  - cc65 is zlib: "Altered source versions must be plainly marked as such… This notice may not be removed or
    altered from any source distribution". 569 source files carry it.
  - Our 233 added files say "oocc: …" and name no holder; one says "the oocc authors".
  - test/val, ref and misc hold 43 GPL files (SDCC's tests; COPYING.GPL is missing) and 40 under LCC's
    non-commercial licence (CPYRIGHT.LCC).
- **What oodos depends on:**
  - `make bin`, `make -C libsrc native816`, and bin/cc65, ca65, ld65, cl65 and ar65;
  - lib/oodos.lib and lib/native816-free-large.lib, and include/native816;
  - options such as `--native816`, `--data-model large`, `cl65 -t oodos` and `--code-name`;
  - the macro `__OOCC_LARGE__`;
  - its pin, read by commit hash from this repository.

  It checks no version or banner text, and it unsets CC65_HOME and its siblings.

## The units

1. **Ours, with attribution.**
   - **LICENSE** is oocc's own, and README.md is rewritten as oocc's: what it is, its targets, how to build, and
     "Origins".
   - **licenses/** holds each origin's licence, as esp32-idf-sht4x does:
     - `cc65_LICENSE` (zlib), with John R. Dunning's notice (src/cc65/copyleft.jrd);
     - `PDCLib_LICENSE` (CC0), with dlmalloc's and tzcode's notes if their code stays;
     - the test corpus's licences (question 6).
   - **Our files' headers** name oocc and its holder. A file derived from cc65 keeps its notice (zlib clause 3)
     and gains a line saying it is altered for oocc.
   - **The version is ours** (question 4): banners, `.fopt`, ca65's `.version` and the generated-file header.
     `__OOCC__` replaces `__CC65__`.
   - **Removed:** HOWTO-Release.md, Code_of_Conduct.md, Contributing.md (its style rules move into a short doc of
     ours), .github (its style checks move to ci/), the Travis files, the `upstream` remote and V2.x's tags
     (question 1).
2. **Drop what no supported target uses:**
   - the 6502 libraries, samples/, targettest/, upstream's cfg/ and asminc/;
   - upstream's headers outside include/native816, except the five the native build uses, which move into it;
   - the six unused tools and dbginfo;
   - util/'s extras;
   - test/err, asm, dasm, standard and todo.

   cl65 loses co65 and grc65. misc.sh's error-message check, which compiles for sim6502, compares against ours.
   doc/'s sgml is replaced by markdown for the options we support (with unit 5).
3. **The compiler is native only:**
   - the 6502 code generator, its optimiser and stdfunc's inlining go;
   - codegen.c keeps the shared functions and calls the native ones directly;
   - the targets are none, oo2 and oodos (question 2);
   - codeinfo and reginfo shrink to what codeent and codeseg need.

   **The guard:** every native compile of the whole corpus (the libraries, test/val, ref, misc, test/oocc, S1, oodos
   programs, both models, plain and `-O`) gives the same assembly before and after, as the unused-variable unit
   showed for 2,824 + 369 compiles.
4. **The assembler and linker** keep the CPUs and formats question 2 decides; the rest go (o65, xex, and the
   other CPUs' tables).
5. **Names and docs** (questions 3 and 9).
   - "native816" goes everywhere. Once the compiler is native only, there is nothing else for it to name:
     - `include/native816/` becomes `include/`, and `libsrc/native816/` becomes `libsrc/` (upstream's 6502 content
       there is gone by then);
     - `make -C libsrc native816` becomes `make lib`;
     - native816.lib, native816-large.lib and native816-free-large.lib become oocc.lib, oocc-large.lib and
       oocc-free-large.lib;
     - native.cfg and native-large.cfg, the run816 runner's configs, become run816.cfg and run816-large.cfg;
     - `--native816` and `__OOCC_NATIVE816__` go, since the compiler is always native (question 9);
     - inside the compiler, the `Native816` flag goes with the 6502 code in unit 3, and codegen816.c and codeopt816.c
       become codegen.c and codeopt.c.
   - The environment variables, the install folder (share/cc65) and the user guide in markdown: the "getting
     started" page 1.0 needs.
   - Counted at 07dbcb6db: "native816" is in 85 files, `Native816` in 24, `NATIVE816` in 9, `n816_` in 15. In oodos,
     it is in oocc.sh (`make -C libsrc native816`, native816-free-large.lib) and oodos2/fs/Makefile (`--native816`,
     `-I $(OOCC)/include/native816`, the library).
6. **PDCLib becomes OOCLib** (question 7).
   - `libsrc/native816/pdclib/` becomes `libsrc/ooclib/`, and its headers `include/ooclib/`.
   - The internal names `_PDCLIB_*` become `_OOCLIB_*` (283 files).
   - README-oocc.md becomes OOCLib's README: what it is, the PDCLib commit it began from, and its changes since.
   - PDCLib is credited in licenses/ (PDCLib_LICENSE, CC0) and in the README's "Origins". Each file derived from it
     says so in its header.
   - The 72 files we don't compile are removed.
   - **The guard:** every compile's assembly is the same as before once `_PDCLIB_` is read as `_OOCLIB_`, and the
     suites pass.

Each unit checks with `ci/check.sh changed`. Units 1-4 change most of the tree, so they run in full on arm64. The
release (1.0) runs on both architectures.

## Questions for the owner

1. **The repository.** **Recommended:** keep this repository and its history, and trim it. The history is part of
   the attribution, and oodos's pin (225b0ca42) and every plan's commit references keep working. A fresh repository
   would break oodos's pin and lose the record of what came from where.
   - Remove the `upstream` remote (github.com/cc65/cc65). Nothing will come from it now.
   - Upstream's V2.12-V2.19 tags stay: deleting tags on Gitea is your call by name, and they're harmless.
2. **The 6502 side.** **Recommended:** the compiler becomes native only, and upstream's 44 targets go. ca65 and
   ld65 keep the 6502, 65C02, W65C02 and 65816 CPUs (the OO family's), and the bin and o816 formats. The other CPUs
   (6502X, DTV, 65CE02, 4510, 45GS02, HuC6280, m740, Sweet16) and o65/xex go.
   - This keeps oodos's option of building its 6502 code with oocc's tools.
   - If you'd rather the toolchain be 65816 only, ca65 keeps just 65816.
3. **Names.** **Recommended:** the tools keep their names (cc65, ca65, ld65, ar65, cl65, od65) for 1.0, so oodos's
   calls to them change nothing (question 9 covers the "native816" names). The things that say "cc65" become ours:
   - CC65_HOME, CC65_INC, LD65_* become OOCC_HOME and so on (oodos unsets the old ones, so it is unaffected);
   - share/cc65 becomes share/oocc;
   - `__CC65__` becomes `__OOCC__`.

   Renaming the executables (e.g. cl65 to oocc) is a later, coordinated change with oodos, if you want it.
4. **The version and banner.** **Recommended:** oocc's own semantic version, starting at 0.9.0 now and 1.0.0 at
   the release. The banner is `ca65 (oocc) 0.9.0 - Git 07dbcb6db`: no 2.19 and no "altered cc65".
   - zlib's "plainly marked" applies to source, which the headers and licenses/ cover.
   - `__OOCC__` is the version as a number (e.g. 0x0900).
5. **The licence and holder.** **Recommended:** zlib for oocc's own code. It is cc65's licence, so a derived file
   and a new one carry the same terms, and it's permissive.
   - The holder is "Jefferson J Hunt @ OOE", as in esp32-idf-sht4x's headers.
   - If you want a different licence (MIT, GPL-3 as sht4x has) or holder text, say which.
6. **The test corpus** (test/val, ref and misc). **Recommended:** keep it as our test corpus, moved under
   test/corpus. It is most of our coverage (318 + 61 + 23 programs).
   - Add the licences its files carry to licenses/: GPL-2.0, which SDCC's 43 files cite but which is missing
     today, and LCC's CPYRIGHT.LCC for its 40 files.
   - These are test inputs, not part of what oocc ships.
   - The alternative is to drop those 83 files and lose their coverage.
7. **OOCLib.** **Recommended:** PDCLib becomes OOCLib, internal names included (`_PDCLIB_` to `_OOCLIB_`). We
   don't take PDCLib's changes any more; the floating-point stage takes pieces by hand.
   - The 72 files we don't compile are removed. CF brings back what it needs, rather than carrying it switched off
     as BRIEF.md says today.
   - dlmalloc's and tzcode's notes go with their code.
   - The per-file TEST drivers stay: test/oocc/pdclib.sh, which becomes ooclib.sh, runs them.
   - The alternative is to rename only the folders and the library, and keep `_PDCLIB_` inside. That is less churn,
     but the old name stays visible in every file.
8. **Order.** **Recommended:** 1 (licence, version, banner, README), then 2 (dropping files), then 3 (the compiler),
   then 4 (assembler and linker), then 5 (names and docs) and 6 (PDCLib), then the 1.0 release.
   - Each unit is its own branch with its plan's questions where it has any.
   - oodos is told through you before unit 3, and again before unit 5, since that changes the environment
     variables and install folder.

9. **"native816" for oodos.** oodos uses `--native816`, `include/native816`, `make -C libsrc native816` and
   native816-free-large.lib.
   - **Recommended:** unit 5 renames them all, as above. For one oodos pin move, the old spellings still work with a
     warning: `--native816` is accepted and does nothing, and the old `make` target and library name are aliases.
   - oodos changes its two files (oocc.sh, oodos2/fs/Makefile) when it next moves its pin, and the aliases go in
     the unit after.
   - The alternative is a clean cut: oodos changes its files in the same step it moves its pin.

Say "as recommended", or answer by number. The answers are recorded below, verbatim, before any code.

## The owner's answers (2026-12-08)

"as recommended"

1. Keep this repository and its history, trimmed. Remove the `upstream` remote. Upstream's V2.x tags stay.
2. The compiler becomes native only, and upstream's 44 targets go. ca65 and ld65 keep the 6502, 65C02, W65C02 and
   65816 CPUs and the bin and o816 formats. The other CPUs and o65/xex go.
3. The tools keep their names for 1.0. CC65_HOME and its kin become OOCC_*, share/cc65 becomes share/oocc, and
   `__CC65__` becomes `__OOCC__`.
4. oocc's own semantic version: 0.9.0 now, 1.0.0 at the release. The banner is `<tool> (oocc) <version> - Git
   <sha>`, and `__OOCC__` is the version as a number.
5. zlib for oocc's own code. The holder is "Jefferson J Hunt @ OOE".
6. test/val, ref and misc stay as our corpus, under test/corpus, with their GPL-2.0 and LCC licences in licenses/.
7. PDCLib becomes OOCLib, internal names included (`_PDCLIB_` to `_OOCLIB_`). The 72 files we don't compile are
   removed, and the TEST drivers stay.
8. The order is units 1, 2, 3, 4, 5 and 6, then the 1.0 release. oodos is told through the owner before units 3
   and 5.
9. "native816" is renamed everywhere in unit 5. The old spellings (`--native816`, the make target, the library
   names, `include/native816`) keep working with a warning for one oodos pin move, and go in the unit after.

## Progress, unit 1 (branch fork/u1-ours, 2026-12-08)

Built; not yet reviewed or merged.

- **The version** (923681f76): 0.9.0, oocc's own. Every tool's banner is `<tool> (oocc) 0.9.0 - Git <sha>`, and the
  same string is in cc65's "File generated by" line and `.fopt compiler`, ca65's translator option and listing
  header, and the other tools' generated headers. `__OOCC__` and ca65's `.version` are
  `major * 0x10000 + minor * 0x100 + patch`, a byte a part: 0.9.0 is 0x0900, as answer 4 has it, and 1.0.0 is
  0x10000. (The brief's `major*0x100 + minor*0x10 + patch` gives 0x0090 for 0.9.0, not 0x0900.) `__CC65__` is no
  longer defined; the five test programs, three samples and targettest that tested it test `__OOCC__`.
  ci/check-banner.sh checks the whole form.
- **The licences** (cd01ffe18): LICENSE is oocc's (zlib, "Copyright (c) 2026 Jefferson J Hunt @ OOE"). licenses/
  holds cc65_LICENSE, cc65-Dunning_NOTICE (src/cc65/copyleft.jrd, moved), PDCLib_LICENSE (with dlmalloc's and
  tzcode's notes), SDCC-tests_LICENSE (GPL-2.0, from /usr/share/common-licenses/GPL-2) and LCC-tests_LICENSE.
  - The 43 GPL files' headers say only "GPL, read COPYING.GPL": no version. 42 are SDCC's; test/ref/otccex.c is
    OTCC's, and its header says "GPL (?)". The heading in SDCC-tests_LICENSE says so.
  - LCC's 40 are in test/val, ref, misc and one in test/err.
- **README.md** is oocc's, with "Origins". HOWTO-Release.md, Code_of_Conduct.md, Contributing.md, .github/,
  .travis.yml and Makefile.travis are gone; .github/checks is ci/style/, and Contributing.md's style rules are
  doc/style.md. BRIEF.md's upstream, licence and 6502 lines point here.
- **Headers** (b65f3ad21, 2914ac0db): 223 of oocc's own source files carry its notice; 77 of cc65's files that oocc
  altered (the 55, and those this unit's version change touched) carry "Altered for oocc by Jefferson J Hunt @ OOE,
  2026" with cc65's notice untouched.
- **The guard:** with the version lines filtered out, main's compiler (07dbcb6db) and this branch's give the same
  assembly for the six native libraries' 369 sources, compiled from the same sources, and for the 1,878 compiles of
  test/oocc, oo2, oodos, val, ref and misc (both models, plain and -O; the same 118 refused by both). From each
  tree's own sources, the 20 compiles that differ are the five test/oocc/c programs that pass `__LINE__`, each value
  one greater (1,372 lines), the line the notice added.
- **The map** (f837107ca): the first `ci/check.sh changed` stopped at its first step, since `select` matches removed
  paths too and cd01ffe18 had dropped .github/'s, .travis.yml's and Makefile.travis's rules with the files. They
  are back, under a heading saying why.
- **The check:** `ci/check.sh changed` on arm64, full (check.sh changed): "oocc ci (changed: diff free full irq
  large misc native oo2 oo2-lib oo2-s1 oodos oodos-ld65 oodos-osh oodos-run oodos-suites pdclib ref run run816
  split upstream6502 val) PASSED: f837107ca on aarch64". No remote gate.
- **Left alone:**
  - the `upstream` remote: the repository has none (only origin);
  - the .out, .keys and .pin files and ci/test-map.txt, which are data;
  - .gitignore and the .vcxproj files, which carry no notice;
  - doc/'s sgml, which still calls oocc "an altered version of cc65" in three places (unit 2 replaces it);
  - src/Makefile's zip target, which still points at cc65's GitHub commits;
  - test/CPYRIGHT.LCC and PDCLib's COPYING.CC0 and 3rdPartySources.txt, where they are, for units 2 and 6.

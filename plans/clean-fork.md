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
- the oodos target, OO-2 programs (linked with their library and config, as now), ld65's o816 format, and the
  freestanding library;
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
   - the targets are none and oodos (question 2; corrected 2026-12-08: there was never an `oo2` compiler target,
     plans/c2-oo2.md answer 6 deferred it);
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

## Progress, unit 2 (branch fork/u2-drop, 2026-12-08)

Built; not yet reviewed or merged. 3,005 files removed, 277,373 lines, against main bbd69fe49.

- **libsrc** (98b3e5563): the 47 6502 library folders (2,167 files, 144,332 lines) and NameClashes.md (380 lines).
  libsrc/Makefile keeps native816, install, zip and the clean targets; `all` and `lib` build the native libraries,
  and `make -C libsrc native816` is as it was. The top-level `lib` target builds them; `libtest` is gone.
- **samples/ and targettest/** (99e65f7e8): 136 and 70 files (13,813 and 7,289 lines), with the top-level samples
  target.
- **cfg/ and asminc/** (eb2822870, 23221749e): 91 configurations (4,231 lines) and 80 include files (10,957 lines).
  Stayed: cfg/oodos.cfg, asminc/oocc816.inc, and two of ca65's macro packages, which `.macpack` reads from asminc:
  longbranch.mac, which every file the compiler generates names (the native libraries didn't assemble without it),
  and generic.mac, which oodos's 6502 sources use. cpu.mac (obsolete), module.mac (6502 drivers) and the targets'
  packs went.
- **include/** (5eb2d45db, 6bb3eaac8): 126 headers (17,843 lines) and their folders. Six moved into
  include/native816 (found by `cc65 --create-full-dep` over the libraries' and the test folders' 758 sources):
  time.h, unistd.h, fcntl.h and conio.h (the library and the corpus), sys/types.h (unistd.h's companion; nothing
  includes it natively, but the brief named it), and cc65.h (test/corpus/val/lib_common_mulxx.c's mul20() and
  mul40(), which the native library has). conio.h no longer includes <target.h>, which chose a 6502 target's header
  (none natively); 5eb2d45db's message describes that edit, but it landed in 6bb3eaac8. libsrc/native816/Makefile
  and test/oocc/pdclib.sh no longer search include/. zlib.h, lz4.h, lzsa.h and zx02.h went, so test/corpus/val's
  lz4, lzsa1, lzsa2, zx02 and zx02_fast, never built natively (val.sh's answer 3 (i): cc65's 6502 decompressors),
  no longer compile.
- **src tools** (c86957220): sim65 (7,916 lines), da65 (12,410), grc65 (1,259), chrcvt65 (793), sp65 (6,426), co65
  (2,415) and dbginfo (10,031): 137 files, 41,250 lines, with their .vcxproj files and cc65.sln's entries.
  src/Makefile builds ar65, ca65, cc65, cl65, ld65 and od65; its test target built only dbginfo and dbgsh, and
  went. cl65 no longer starts co65 or grc65: a .o65 (and .emd, .joy, .mou, .ser, .tgi) or .grc input is an error
  ("o65 object files are not supported (no co65)", "GEOS resource files are not supported (no grc65)"), and the
  options that only fed co65 went (--bss-label, --code-label, --data-label, --zeropage-label, --zeropage-name,
  --o65-model).
- **util/** (969aef4e2): atari, gamate, zlib, ca65html, parse-bsnes-log.awk, util/Makefile and util/.gitignore (11
  files, 1,604 lines). util/run816 stays.
- **The corpus** (2bd874da8): test/val, ref, misc, isequal.c and CPYRIGHT.LCC are under test/corpus, CPYRIGHT.LCC
  beside the 39 files that name it. Their users follow: val.sh, ref.sh, misc.sh, test/oodos/suites.sh, ci's
  comments, README, BRIEF, UPSTREAM-BUGS, doc/oodos.md, licenses/ (LCC's count is 39, test/err/front.c gone) and
  the comments that name corpus files. The three folders' Makefiles, cc65's sim65 runners, went.
- **misc.sh's error checks**: the four NOCOMPILE files were passed if the native compiler's first error was
  `cc65 -t sim6502`'s. Now each must fail to compile with messages equal to a .ref of the native compiler's own, as
  the MESSAGES files are checked. The .refs are new (none had one): bug2304-implicit-func.ref (3 lines),
  struct-by-value.ref (4), pptest2.ref (21) and sitest.ref (44), each the same in both models, plain and -O, and
  the same as main's compiler gives; each first error is the 6502's. sitest's whole output differs from the 6502's:
  natively there is no imaxdiv_t error (PDCLib's <inttypes.h> has it), and oocc's set-but-never-read warning is in
  it. No existing .ref changed.
- **test/** (38a3c1b06): test/err (87 files), dasm (14), standard (5), standard_err (2) and todo (5), test/Makefile
  and test/readme.txt; test/README.md says what test/ holds.
- **test/asm**: kept cpudetect (13 CPUs), opcodes (12 CPUs' tables), listing (91 tests), scope-merge and err, which
  need ca65 and ld65 alone. They linked by `ld65 -t none` with none.lib; they link by test/asm/asmtest.cfg, a copy
  of cfg/none.cfg, alone, and every reference still matches. Went: test/asm/val and misc (19 files, run on sim65),
  and listing/080-sp-compat.s, which tested the 6502 library's `sp` warning through asminc's zeropage.inc.
  `make -C test/asm` runs them (a changed reference byte fails it); the top-level `test` and `check` run it, and
  ci/check.sh's new group asm. (38a3c1b06's message says 13 opcode CPUs and 101 listing tests: 12 and 91.)
- **ci** (953f90f0d): upstream6502 and its steps went (src's tests, util, the 6502 libraries, checksp and
  ci/style/checksp.sh, `make test`, samples, targettest); `when asm asm make -C test/asm` runs after the banner
  check. The answer that shared compiler, assembler and linker code runs the 6502 suites lapsed with them: ca65's,
  ld65's and src/common's code, the Makefiles and isequal.c choose asm. The removed paths keep rules choosing
  nothing, under their own heading, so that select has one across this branch; they can go once no branch
  compares across unit 2. `test_map.py check`: 1,878 paths, 133 rules.
- **Docs** (a7bc50e58): 47 sgml files (26,993 lines): the six tools', the 31 platforms', and ten on the 6502
  libraries and their use (library, funcref, dio, tgi, smc, decompression, debugging, intro, using-make,
  customizing). ar65, ca65, cc65, cl65, ld65 and od65's stay until unit 5, with cpus, coding and cc65-intern;
  index.sgml lists them. README says what is gone and what of the 6502 side stays; BRIEF says what unit 2 removed.
- **Stayed, and why:** the compiler's 6502 back end and targets (unit 3; `cl65`'s default target is still c64);
  ca65's and ld65's CPUs and the o65 format (unit 4; index.sgml still points at o65's description); cl65's
  `--module`, which links an o65 module (unit 4); the "native816" names (unit 5).
- **The guard:** main's tree (bbd69fe49) and this branch's, each built from its own sources: the six native
  libraries' 369 assembly files are the same (version lines filtered). Of the 1,878 compiles of test/oocc, oo2,
  oodos and the corpus (both models, plain and -O), compiled from this branch with the corpus at its old paths
  (through links), 1,858 are the same and 118 refused by both; the other 20 are the five decompressor programs,
  now refused. From the corpus's new paths, 96 more differ only in the file name in `__FILE__` and assert's
  strings.
- **Run while building:** misc.sh (all four modes), val.sh and ref.sh (small plain, large -O), pdclib.sh, and
  `make -C test/asm` pass.
- **The first check** stopped at test/oocc/free/link.sh: its must-fail program, and free/run.sh's free.c, include
  <string.h> but were compiled with no -I, so they had found cc65's 6502 include/string.h by the compiler's own
  search path. Both now search include/native816 (PDCLib's string.h), as every other native compile does; free.c's
  assembly changes with the header (its imports and string labels), and both scripts pass, free/run.sh plain and -O.
- **The check:** `ci/check.sh changed` on arm64, full (check.sh changed): "oocc ci (changed: asm free full large misc
  native oo2 oodos oodos-suites pdclib ref run split val) PASSED: 4911d7fc8 on aarch64". No remote gate.

## Progress, unit 3 (branch fork/u3-native, 2026-12-08)

Built; not yet reviewed or merged. The compiler is native only: src/cc65 lost 33,037 lines and gained 696 against
main 02a70a730 (78 files; its .c and .h files went from 85,584 lines to 53,243). The whole branch: 98 files, 36,166
lines removed.

- **Always native** (1ff3ad62f, 65f278166): the compiler generates native 65816 code with or without `--native816`,
  which is accepted and does nothing until unit 5; the Native816 variable went once nothing read it.
  `__OOCC_NATIVE816__` is still defined.
- **The 6502 optimizer** (506c67991): 17 copt*.c/h pairs and codeoptutil.c/h. codeopt.c is RunOpt alone (RunOpt816
  with -O, FitBranches816 without); coptjmp.c keeps the four steps the native optimizer calls (OptJumpCascades,
  OptDeadJumps, OptDeadCode, OptBranchDist) and their helpers. --debug-opt, --debug-opt-output, --disable-opt,
  --enable-opt and --list-opt-steps went; ci/style/sorted_codeopt.sh with them.
- **codegen.c** (910f87c1a): its 73 dispatchers call the n816_ functions; the 6502 bodies went (4,265 lines).
- **The front end** (6c88760a5): expr.c's 6502 paths (php/regsave, the old call and argument code, the variadic
  path), function.c's and locals.c's register variables and fastcall push, goto.c's computed goto (still refused
  by n816_todo, the same messages), stdfunc.c's inlining with stdnames.c.
- **Targets and CPU** (1d9f02402): the compiler's targets are none and oodos (`oo2` was never one: the owner's
  answer 2), its CPU the 65816 alone; another target or CPU is an error. src/common/target.c's table is unchanged,
  shared by ca65, ld65 and cl65 (unit 4); cl65's default target is none, and `cl65 --list-targets` still lists
  the 6502 targets until unit 4. `cl65 -t oodos` and `ld65 -t oodos`'s config search work.
- **codeinfo and reginfo** (942647a47): codeinfo.c keeps IsZPArg and cc65's zero page names: whether an argument is
  a zero page address decides an instruction's addressing mode and size, so branch distances and the code split.
  reginfo.c/h, Use/Chg, the register tracking and GetFuncInfo went; `-d`'s annotation is the size alone.
- **The inert options** (a1546ae8a, the owner's answer 3): -r, -Or, -Os, --register-vars, --register-space,
  --inline-stdfuncs and --eagerly-inline-funcs are unknown options (cl65's -r, --register-vars and
  --register-space too), and the macros only they defined went. The register-variable code went: E_LOC_REGISTER,
  CF_REGVAR, the regbank names, SymEntry's V.R. A register parameter keeps SC_REGISTER until its function's body,
  since a type name shows it. Stayed: the #pragmas register-vars, regvaraddr, inline-stdfuncs and
  allow-eager-inline, accepted and doing nothing, which test/corpus/val/pragmas.c uses.
- **Still there, unused natively:** the ZP names of cc65's 6502 runtime in codeinfo.c's table (harmless; they
  decide nothing the native back end writes), the SC_REGISTER storage class for parameters (above), and the "6502"
  in a few file banners (codegen.c, codeinfo.c), for unit 5's renames.
- **The corpus and map** (0f94a5318): test/corpus/val's lz4, lzsa1, lzsa2, zx02 and zx02_fast went, and val.sh's
  list of programs not run with them. ci/test-map.txt lost the rules for paths units 1 and 2 removed, and src/cc65's
  three rules are one; `test_map.py check`: 1,783 paths, 100 rules.
- **Tests** (a1702fdd2, the owner's answer 1): run.sh's check that a 6502 compile of err/unusedset.c gave no
  warning went, the first check having failed on it (71 passed, 1 failed); the native checks stay.
- **Docs** (7c43304c9, a1546ae8a): doc/cc65.sgml (usage, options, targets, macros, pragmas, register variables),
  doc/cl65.sgml's usage, doc/coding.sgml, README, BRIEF; UPSTREAM-BUGS.md's 6502 column says each bug was closed by
  removal (the compiler's in unit 3, the library's two in unit 2).
- **The guard**, after each compiler commit: 500 files of the corpus (the six native libraries' sources aside:
  test/oocc, test/oo2 and S1, test/oodos, test/corpus val, ref and misc), both models, plain and -O, compiled by
  main a1b3a308f with --native816 and by the branch with and without it: 6,174 files (assembly, messages, exit
  codes; version lines filtered), 0 differ, both ways. The six native libraries' assembly: 369 files, 0 differ.
  `-E -dP` the same. Register parameters and locals, & of one, %o in asm and sizeof in a prototype: as main's.
- **oodos, byte for byte:** oodos origin/main and oofs 2e75c89, built by its tools/toolchain/oocc.sh with main
  02a70a730 and the branch (7c43304c9, then a1546ae8a): OOFS.BIN, ECHO.816 and CTEST.816 are the same. os.lib
  differs only in its object's debug file names and times.
- **The first check** (7c43304c9) failed run.sh's unused-set check, 71 passed and 1 failed: its 6502 half (the owner's
  answer 1, above).
- **The check:** `ci/check.sh changed` on arm64: "oocc ci (changed: diff native oo2 oodos oodos-suites run val) PASSED: a1546ae8a on aarch64". Its differential: 2,000 agreed (seeds 1001-3000) and 500 in the large model
  (3001-3500), 0 failed. No remote gate.
- **The review's fixes** (U3R-1 to U3R-3, the owner's "as recommended"):
  - U3R-2 (f5010db8f, b19a4de96): 16 functions nothing called (with n816_cmp, which only g_cmp called), 5 unused
    header items and locals.h's three declarations without a definition went; util.c/h with PowerOf2, their only
    function. Each was checked unreferenced over src/.
  - U3R-3 (e527eb715): & of an object declared register, or of a part of one, and its array (or an array in it)
    used as a pointer, are "Cannot take the address of a register variable" again, line for line as gcc; a
    subscript and sizeof aren't. A register auto keeps SC_REGDECL. test/oocc/err/regaddr.c (run.sh) requires the
    error on its seven ERR lines and no other message; main compiles them all silently.
  - U3R-1 (1b844b5cb): cl65.sgml's default target (none) and its -Oirs example; cc65.sgml's --native816
    conditions, the 6502 split sentence and the register-bank exception; pdclib.sh's comment; the register docs
    say the address rule.
  - The guard at 1b844b5cb: 6,174 corpus files with and without --native816 and 369 library files, 0 differ (no
    corpus file takes the address of a register object); oodos's OOFS.BIN, ECHO.816 and CTEST.816 the same as
    main's.
  - The check: "oocc ci (changed: diff native oo2 oodos oodos-suites pdclib run val) PASSED: 1b844b5cb on
    aarch64"; native tests 73 passed, the differential 2,000 and 500 agreed, 0 failed.

### Unit 2: the owner's answers (2026-12-08)

"1,2,4,5 as recommended."
1. test/oocc/free's two programs now compile with `-I include/native816`. Before, they silently used cc65's 6502
   string.h. Accepted as a test fix.
2. misc.sh's four must-not-compile tests compare their full error output with our own .ref files. Accepted.
4. The test map's catch-all rules for removed folders, which choose nothing, are removed in unit 3.
5. No separate review; merge. The guard showed identical library and test/oocc assembly, and oodos's OOFS.BIN,
   ECHO.816 and CTEST.816, built by oodos's oocc.sh with main and with this branch, are byte-identical.

3 (the five corpus programs that need cc65's 6502 decompressors, lz4, lzsa1, lzsa2, zx02 and zx02_fast): the owner
asked whether porting the decompressors to the 65816 has future value. The answer is pending.

### Unit 2's question 3, and the order (the owner, 2026-12-08)

"as recommended, start unit 3"
- The five corpus programs that need cc65's 6502 decompressors (lz4, lzsa1, lzsa2, zx02, zx02_fast) are dropped in
  unit 3. If oodos or the OO-2 later wants compressed images, a small C library unit adds them then (ZX02 or LZ4
  first), with these tests from git history as its check.
- The order stays as planned: unit 3, then 4, then 5 (the "native816" rename comes after the compiler is native
  only).
- oodos is told, through the owner, that unit 3 removes the 6502 back end from the compiler, and that nothing it
  calls changes.

### Unit 3: the owner's answers (2026-12-08)

"as recommended"
1. test/oocc/run.sh's `six` check (no "set but never read" warning when compiling for the 6502) goes: there is no
   6502 compile any more. The native checks stay, and the gate continues.
2. The targets stay none and oodos. The plan was wrong to list an `oo2` target: the compiler never had one
   (plans/c2-oo2.md answer 6 deferred it), and OO-2 programs link with their library and config passed by hand.
   `-t oo2` would be a separate decision.
3. The inert 6502-only options (`-r`, `-Os`, `-Or`, `--register-vars`, `--register-space`, `--inline-stdfuncs`,
   `--eagerly-inline-funcs`) and the unreachable register-variable code are removed in this unit, so the options
   become errors. The same guard covers it.

### Unit 3: the review, and the owner's dispositions (2026-12-08)

One round by a fresh read-only reviewer at 7b5c5c3da: no correctness bug. The owner: "as recommended".
- U3R-1 (docs and comments that describe removed behaviour: cl65's c64 default, the `-Oirs` example,
  "with --native816", the 6502 and register-bank text, pdclib.sh's -Or/-Os comment): fixed.
- U3R-2 (16 functions and 5 header items with no caller; InitRegVars/DoneRegVars declared, never defined): removed.
- U3R-3 (`&` of a `register` object compiles silently; C forbids it; not a regression from main): fixed, an error
  again, with one must-fail test.
- U3R-4 (cl65 still lists and accepts 6502 targets until cc65 refuses): accepted; unit 4 trims the targets.
- U3R-5 (an already-erroneous program reports 2 errors, not 3): accepted.
- A. The builder's removal of cl65's -r, --register-vars and --register-space: kept.
- B. The four inert #pragmas (register-vars, regvaraddr, inline-stdfuncs, allow-eager-inline): kept; unit 6 may
  decide whether they go.

## Progress, unit 4 (branch fork/u4-trim, 2026-12-08)

Built; not yet reviewed or merged. ca65 and ld65 keep the 6502, 65C02, W65C02 and 65816 CPUs and the bin and o816
formats (the owner's answer 2); the targets are none and oodos everywhere. Against main 7f6f2a4c7 the branch
removes 10,169 lines and adds 244 (84 files): src 5,587 removed, test 3,348, doc 1,232.

- **The CPUs** (574231523): 6502X, 6502DTV, 65SC02, 65CE02, 4510, 45GS02, HuC6280, M740 and Sweet16 went from
  src/common/cpu.c/h, ca65's instruction tables, addressing modes, operand parser, scanner (Q, Z, Rn, @, SP),
  tokens, .P*/.IFP* directives and predefined symbols (easw16.c/h deleted), and the compiler's `__CPU_ISET_`
  macros for them. The CPU_ISET bit values stay as they were, so `.cpu`, the kept symbols and `__CPU__` are
  unchanged; the cpu_t enum is dense. CPU_ISET_65SC02 stays: it is the original CMOS set the 65C02, W65C02 and 65816
  include, and ca65's jmp (abs) check, cc65's coptjmp.c and opcodes.c and test/asm's cpudetect use it. The five targets whose CPU went (supervision, lynx, pce, c65,
  mega65) went with it.
- **The targets** (14cae3584): src/common/target.c's table is none, module (until the next commit) and oodos, and
  the Atari, OSI, PET and Agat character tables went; ca65's per-target symbols with it. cl65 --list-targets lists
  none and oodos. (The message says "39 other" targets; it was 37, five having gone in the commit before.)
- **The formats** (729955f5d): ld65's o65.c/h, xex.c/h and extsyms.c/h, the config's o65 and atari formats and
  their attributes, --module-id; cl65's --module and --module-id; the module target. BINFMT_O816 keeps its value.
  od65 and ar65 needed nothing.
- **Errors:** `ca65 --cpu 4510` "Invalid CPU: '4510'"; `.P4510` "'.P4510' is not a recognized control command";
  `.setcpu "huc6280"` "CPU not supported"; `-t c64` refused by ca65, ld65 and cl65; `FORMAT = o65` "File format
  expected but got 'O65'", with a note naming bin, binary and o816; an o65 FORMATS entry "Format attribute
  expected"; --module-id and --module unknown options. Each is plain from the code, so no must-fail test was added.
- **Tests that went with the CPUs:** test/asm/opcodes' nine (6502x, 6502dtv, 65sc02, 65ce02, 4510, 45GS02,
  huc6280, m740, sweet16; .s and .ref), cpudetect's nine refs for them, listing/210 (absx-idx-45gs02, with its
  control and ref). cpudetect.s, allinst.inc and listings 109, 110 (65SC02 to 65C02), 211 and 313 lost their
  removed-CPU parts; their new refs are the old ones with the removed bytes cut out.
- **Docs** (093570eaf, a836d37e1): ca65.sgml, cpus.sgml (65SC02's section stays, as the original CMOS set),
  cc65.sgml's macros, ld65.sgml's targets and FILES/FORMAT (bin and o816, pointing at doc/oodos.md), cl65.sgml's
  usage and an OODOS example in place of `-t c64` (checked: both its four steps and its cl65 line build
  ECHO.816), index.sgml, README. The first gate stopped at checkstyle on tabs pasted from cl65 -h; a836d37e1
  expanded them.
- **The test map** needed no change: the removed paths match src/ca65/, src/ld65/ and test/asm/; `test_map.py
  check`: 1,744 paths, 100 rules.
- **The guard, after each commit.** Byte identity is not possible for real ca65 objects: every predefined symbol's
  name is in the object's string pool, and -g lists them, so removing CPU symbols changes every object. So the
  guard builds the branch a second time with ca65 also predefining the removed symbols, main's values in main's
  order; that build's objects must equal main's, which tests everything else.
  - The six native libraries: 760 files (369 .s, 391 .o), 0 differ, at each commit.
  - Every kept CPU's mnemonics by 60 operand forms (the 65816 in 6 variants): 51,240 sources, 109,970 outputs
    (objects, messages, exit codes; 7,490 assemble), 0 differ. With the real build, messages and exit codes the
    same, the objects differing in the string pool alone.
  - Main's test/asm with the guard build: 202 files differ, all the removed CPUs' tests and the parts of
    cpudetect.s and listings 109, 110, 210, 211 and 313 for them; the kept CPUs' opcode, listing and cpudetect
    outputs are main's. `make -C test/asm` passes.
  - oodos, byte for byte: oodos origin/main and oofs 2e75c89, built by its oocc.sh (scratch XDG_CACHE_HOME,
    OOCC_PIN) with main and with each commit: OOFS.BIN, ECHO.816 and CTEST.816 the same.
- **The check:** `ci/check.sh changed` on arm64 (full, since check.sh's comment changed): "oocc ci (changed: asm
  diff full native oo2 oodos oodos-suites) PASSED: a836d37e1 on aarch64"; native tests 73 passed, the differential
  2,000 and 500 agreed, 0 failed. No remote gate.
- **Stayed, for the owner** (the questions below): ca65's .macpack docs for apple2, atari, cbm and module (their
  files went in unit 2); ld65's Relocatable machinery and SF_ZP, now never true; cl65's --print-target-path;
  cl65's .grc/.o65 refusals; EATab's comments.

- **The review's fixes and the owner's answers** (eedfe574e to e8dcf4374):
  - Question 2 (eedfe574e): ld65's Relocatable, RelocatableBinFmt and SF_ZP went; `type = zp` is accepted (a BSS
    segment), and __<area>_FILEOFFS__ is defined for every memory area, as it was for every non-relocatable one.
  - Question 5 (416d0d47d): `.setcpu "x"` gives "Invalid CPU: 'x'", --cpu's words, not "CPU not supported".
  - Question 6 (84bccf40f): EATab's comments lost seo, set, slw, tst and rrf.
  - Question 3 (bfade6e80): cl65 --print-target-path and src/Makefile's CL65_TGT went. That commit also holds
    cl65's half of U4R-1 (the same file).
  - U4R-1 (bfade6e80, 53030adc7): a `none` link (cl65's and ld65's default) fails with "Target 'none' has no
    linker config: link with -C <config> (or -t oodos)", and ld65 without -t or -C says the same after "Memory
    configuration missing"; the docs and README say it.
  - U4R-2, questions 1 and 3 (e8dcf4374): ld65's -S, ca65's TASS example, cl65's co65 mentions, the
    CPU_ISET_65SC02 line; the .MACPACK apple2, atari, cbm and module sections; --print-target-path's section and
    cl65's usage text. Question 4: cl65's refusals stay. Question 7: CPU_ISET_65SC02 stays.
  - The guard at 53030adc7 (the docs commit changes no code): the libraries' 760 files, 0 differ; an OODOS program
    linked by main's and the branch's ld65 to o816 (oodos.cfg) and to bin (native816-large.cfg): files and maps
    the same; the instruction sources' 109,970 outputs, 0 differ; main's test/asm with the guard build: the same
    202 files differ, the only change since the last round `.setcpu`'s new message in main's removed-CPU listing
    tests; oodos's OOFS.BIN, ECHO.816 and CTEST.816 the same as main's.
  - The check: "oocc ci (changed: asm diff full native oo2 oodos oodos-suites) PASSED: e8dcf4374 on aarch64";
    native tests 73 passed, the differential 2,000 and 500 agreed, 0 failed.

### Unit 4: questions for the owner

1. ca65.sgml still documents `.MACPACK apple2`, `atari`, `cbm` and `module` (and lists atari and cbm under
   .MACPACK), whose files went in unit 2: `.macpack cbm` is "Cannot open include file 'cbm.mac'". Recommend:
   remove those sections and list generic and longbranch only (docs only).
2. ld65's Relocatable memory-area flag, RelocatableBinFmt and SF_ZP ("o65 only") are now always false: bin and o816
   are written as placed. Recommend: remove them in a follow-up, guarded by the o816 and library byte identity;
   keep `type = zp` as a segment type.
3. cl65's --print-target-path prints a target/ directory oocc doesn't ship. Recommend: remove the option.
4. cl65 still refuses .grc and .o65/.emd/.joy/.mou/.ser/.tgi inputs by name ("no grc65", "no co65"). Recommend:
   keep; the error is clearer than "unknown file type", and it costs a few lines.
5. `.setcpu "huc6280"` says "CPU not supported" without the name, where `--cpu` says "Invalid CPU: '4510'".
   Recommend: name it (a one-line change, cc65's message as it was).
6. ca65's EATab comments still name removed CPUs' mnemonics among the kept ones (Table 0: seo, set, slw;
   Table 1: tst). Recommend: trim them in the follow-up of question 2 (comments only).
7. The 65SC02: its CPU went, its instruction-set bit stayed (above). Recommend: keep it so.

### Unit 4: the review, the questions, and the owner's answers (2026-12-08)

One round by a fresh read-only reviewer at 7bfd7315a: no code defect (instruction tables match main's; 120,183
sources assembled and linked by the real tools of both trees, 0 differences). The owner: "as recommended".
- U4R-1 (docs present `-t none` as a link target; none.cfg went in unit 2, so it fails as on main): fixed. The
  docs say a `none` link needs `-C <config>`, and ld65 and cl65 say so in their error.
- U4R-2 (ld65 -S naming apple2, ca65's TASS `.prg` example, cl65 listing co65, the CMOS-set line): fixed.
- U4R-3 (time.h's CLOCKS_PER_SEC branches for macros nothing defines): deferred to unit 5 (include/native816).
- Questions: 1 the removed .macpack docs go; 2 Relocatable, RelocatableBinFmt and SF_ZP go (`type = zp` is still
  accepted); 3 `cl65 --print-target-path` goes; 4 cl65's refusal of .grc/.o65/driver files by name stays;
  5 `.setcpu`'s error names the CPU (new; main never named it); 6 the comments naming removed instructions go,
  rrf too; 7 CPU_ISET_65SC02 stays (ca65's jmp (abs) check, cc65's coptjmp.c and opcodes.c use it).
- The first gate's checkstyle failure (TABs in doc/cl65.sgml, written in this unit), which the builder fixed
  without stopping: accepted.

### Unit 5: answer 9 revisited (the owner, 2026-12-08)

The corrected fact: oodos2/fs/Makefile (oodos origin/main 0601190) passes `--native816` and
`-I $(OOCC)/include/native816` and fails the OOFS.BIN build on any compiler message for fs.c, cpm.c or ld.c, so a
compiler warning on an old spelling breaks oodos's unchanged build.

"1=b, 2 as recommended, 3 I will update oodos that we are doing a clean cut."
1. (b) The compiler warns on `--native816` and on `-I .../include/native816`; oodos's unchanged build fails, so
   oodos changes oocc.sh and oodos2/fs/Makefile in the same step it moves its pin (a clean cut). The make target and
   the old library names keep their aliases (a make warning; copies), and all the aliases go in the unit after.
2. The .sgml docs stay in this unit, updated for the new names; a markdown getting-started page is added.
   Converting the rest belongs to the 1.0 user guide.
3. The owner tells oodos it is a clean cut.

oodos's reply, through the owner (2026-12-08): oodos stays pinned at oocc 225b0ca4 and moves once, to 1.0, so it
needs none of the old "native816" spellings. These stay exactly as they are, with no rename or alias: `cl65 -t
oodos`, oodos.lib, oodos.cfg, `--data-model large` and `__OOCC_LARGE__`. Every user-visible rename is listed in
the Progress section, for the 1.0 notes.

The owner: "just drop the aliases, dont resend." This supersedes 1's aliases: `--native816` is an unknown option,
`__OOCC_NATIVE816__` is not defined, and `make -C libsrc native816`, the old library names and include/native816
are gone. The guard of oodos's unchanged build goes with them; its build with the new names (a patch to oocc.sh and
oodos2/fs/Makefile, kept for the 1.0 notes) must give OOFS.BIN, ECHO.816 and CTEST.816 byte-identical to main's.

## Progress, unit 5 (branch fork/u5-names, 2026-12-08)

Built; not yet reviewed or merged. "native816" is gone from the tree outside plans/ (and history: UPSTREAM-BUGS.md's
`Native816` check, a comment in src/cc65/incpath.c), the environment and install folder are oocc's, and there are
no aliases (the owner: "just drop the aliases, dont resend"). Against main 5fc356e69: 413 files, +6,902 -6,970
(most of it moves).

**The renames, for the 1.0 notes.** Every user-visible name that changed:

| Was | Is |
|---|---|
| `include/native816/` | `include/` (the headers moved up; cc65 finds them beside its `bin/` for every target, so a run816 program needs no `-I`) |
| `libsrc/native816/` | `libsrc/` |
| `make -C libsrc native816` | `make lib` (top level, or `make -C libsrc lib`) |
| `lib/native816.lib`, `native816-large.lib`, `native816-free-large.lib` | `lib/oocc.lib`, `oocc-large.lib`, `oocc-free-large.lib` |
| `lib/native816.cfg`, `native816-large.cfg` (sources `libsrc/native816/native.cfg`, `native-large.cfg`) | `lib/run816.cfg`, `run816-large.cfg` (sources `libsrc/run816.cfg`, `run816-large.cfg`) |
| `--native816` | removed: an unknown option |
| `__OOCC_NATIVE816__` | removed: not defined (`__OOCC__` tells oocc from other compilers) |
| `CC65_HOME` | `OOCC_HOME` |
| `CC65_INC` | `OOCC_INC` |
| `CA65_INC` | `OOCC_ASMINC` (the builder's name: question 1) |
| `LD65_LIB`, `LD65_OBJ`, `LD65_CFG` | `OOCC_LIB`, `OOCC_OBJ`, `OOCC_CFG` |
| `$(PREFIX)/share/cc65` (the install folder, compiled into the tools) | `$(PREFIX)/share/oocc` |
| `libwrk/native816`, `native816-large`, `native816-free-large` (build folders) | `libwrk/oocc`, `oocc-large`, `oocc-free-large` |

Unchanged, by oodos's reply: `cl65 -t oodos`, `lib/oodos.lib`, `lib/oodos.cfg` (and cfg/oodos.cfg),
`--data-model large`, `__OOCC_LARGE__`; and `lib/oo2*.lib`, `oo2*.cfg`. The tools keep cc65's names (answer 3).
Behaviour beside the names: cc65 no longer searches `include/native816` before `include/` for `-t oodos` (one
folder now); `make install` copies include/'s folders' headers (pdclib/, oocc/, sys/, arpa/), which it didn't
from include/native816; the old environment names are not read.

**The commits:**
- 0ddea9188: include/native816 is include/ (git mv), and cc65's oodos-only search of it goes.
- 1dd5adb7b, d46f52369: libsrc/Makefile's install, zip and clean targets move into the library's Makefile and the
  forwarder goes; then libsrc/native816 is libsrc (git mv; `git log --follow libsrc/Makefile` reaches the library's
  history). `make lib`; ci/check.sh and ci/oodos-suites.sh use it.
- aac149e2d: oodos's reply and the owner's "drop the aliases", under answer 9 revisited.
- 1ff356295, 80a206494: the library and config names. 1ff356295 holds only the two configs' git mv: the add of its
  edits failed on a moved path and the commit went ahead; 80a206494 is the rest, its message says so. The tests
  name a model's config apart from its library (CFGNAME; `cfg` in irq/run.sh).
- f421e8bbf: `--native816` and `__OOCC_NATIVE816__` go. PDCLib's _PDCLIB_internal.h and stdinit.c and test/oocc/c's
  rvarray.c and rvend.c test `__OOCC__` instead; cc65.sgml documents `__OOCC_LARGE__` in the macro's place.
- 7fd9a2301, 839567004: codeopt816.c is codeopt.c. codeopt.c held only RunOpt, which moved to codeopt816.c's end
  (its header credits cc65's codeopt.c); codeopt816.h's declarations moved into codeopt.h; then git mv.
- 70b35bd35, 8c99d3b31: codegen816.c is codegen.c. The old codegen.c (the shared functions and the g_* dispatchers)
  moved to codegen816.c's end with its cc65 notice in the header; codegen816.h's declarations into codegen.h; then
  git mv. Each file keeps the history of its larger part (codegen816.c's, codeopt816.c's; codegen.h's, codeopt.h's).
  One edit beyond the move: AbsName's buffer is 258 bytes, since gcc, seeing GetLabelName's 256-byte buffer in the
  same file, failed -Werror's format-truncation; a label is at most 64 characters and an offset, so no output
  changes. The n816_ prefix and the 816 names (RunOpt816, StepOn816 ...) stay: question 2.
- 69bb19958: U4R-3, time.h's CLOCKS_PER_SEC for OODOS alone; thirteen 6502 targets' branches went.
- 396db54b3: the OOCC_* environment and share/oocc; the sgml search-path sections name them, the compiled-in
  folders and the folder beside the binary (ld65's object path is lib/ under OOCC_HOME, as the code has it; the doc
  said obj/). Checked by hand: each new variable is read and the old ones aren't.
- 987d06b50: doc/getting-started.md (building and installing, a hello for OODOS and for run816 in both models, the
  models' libraries and configs, where things are, the environment), linked from README and doc/index.sgml. Each
  command on it was run, from the tree and from a fresh tree built with PREFIX and installed. The sgml stays
  (answer 2), updated for the names.

**The guard** (main 5fc356e69 built from `git archive`, against the branch at each code commit; at the end, HEAD
987d06b50):
- The libraries: 369 .s and 391 .o (objects compared section by section, the version string and the sources'
  times aside), 0 differ, once paths are mapped old to new. The one content difference in the objects is the C
  objects' source name in the string pool, "../../libwrk/native816/x.s" from libsrc/native816 read as
  "../libwrk/oocc/x.s" from libsrc (ca65 records the name it was given). lib/'s 11 files: run816.cfg and
  run816-large.cfg differ from native816.cfg and native816-large.cfg in one comment line each, naming the library.
- The corpus (496 sources of test/oocc, oo2, oodos and corpus val, ref and misc, and S1's 25; four modes: small,
  small -O, large, large -O; assembly, messages and exit codes, version lines filtered): with `-I include` 6,130
  files, and with `-t oodos` and no `-I` 6,140 files, 0 differ, compiled from the branch's own sources. From
  main's sources, only rvarray.c and rvend.c differ (10 and 12 files): they test the removed `__OOCC_NATIVE816__`.
  No message differs: no compile names a header's path or an option the unit renamed.
- oodos (origin/main 0601190, oofs 2e75c89), built by its oocc.sh and oodos2/fs/Makefile patched for the new names
  (scratch XDG_CACHE_HOME, OOCC_PIN=987d06b50): OOFS.BIN, ECHO.816 and CTEST.816 byte-identical to main's; no
  warning in fs.c, cpm.c, ld.c or liboofs (warnings.txt empty, as main's), and the library build's 12 warnings are
  main's. The patch (oocc.sh: `make lib`, oocc-free-large.lib, unset OOCC_*; fs/Makefile: no --native816,
  `-I $(OOCC)/include`, oocc-free-large.lib; head.s's comment) is kept for oodos's 1.0 move:
  /tmp/claude-1000/s/128337959258/scratchpad/u5/oodos-new-names.patch. oodos's unchanged build was not run (the
  aliases went; it fails by design).
- Run while building, after the --native816 commit: run, val, ref, misc, pdclib and split in both models, large,
  free (link and run), irq, oo2 lib, oodos ld65 and osh, and the differential at 50 seeds a model: all pass.
- `test_map.py check`: 1,740 paths, 99 rules (the libsrc/ and include/ rules follow the paths; the old
  libsrc/Makefile rule went, libsrc/ covers it).
- **The check:** `ci/check.sh changed` on arm64 (full, since ci/check.sh changed): "oocc ci (changed: asm diff free
  full irq large misc native oo2 oo2-lib oo2-s1 oodos oodos-ld65 oodos-osh oodos-run oodos-suites pdclib ref run
  run816 split val) PASSED: 987d06b50 on aarch64"; native tests 73 passed, the differential 2,000 and 500 agreed,
  0 failed. No remote gate.

**The review's fixes and the owner's answers** (f09dad398 to 19e977e6c, "as recommended"):
- Question 4 (f09dad398): run816.cfg, run816-large.cfg, oo2.cfg and oo2-large.cfg moved from libsrc/ to cfg/ (git
  mv), as oodos.cfg is; `make lib` still copies them into lib/. `ld65 -C run816.cfg` finds them by name from the
  tree, an install (share/oocc/cfg) or OOCC_HOME.
- Question 3 (6ddc5c8a7): cl65 adds no target library for target none (it added none.lib, which doesn't exist; main
  fails the same way), and takes `--data-model`, passed to the compiler. `-t oodos` is unchanged. test/oocc/run.sh
  builds ret42.c with `cl65 $MODEL -C $CFGNAME.cfg ... $LIBNAME.lib` and runs it (exit 42), in each model: 74 tests
  now. It fails with main's cl65 (none.lib), and the large link fails if --data-model doesn't reach the compiler.
- U5R-2 (fa99013d1): `-t oodos` links by cfg/oodos.cfg (getting-started.md, oodos.md); getting-started's run816
  hello is one cl65 line in each model, every command run from the tree and from an install.
- U5R-3 and question 5 (edfa81ab7, and libsrc/Makefile's in f09dad398): `make zip` writes oocc.zip; the HTML
  manuals install to share/doc/oocc. `__CC65_STD__` waits for unit 6; `--standard cc65` keeps its name.
- U5R-5 (ab16c9614): the top-level Makefile is main's again.
- U5R-1 (19e977e6c): codeopt.c carries cc65's full notice, with the "Altered for oocc" line, as codegen.c does.
- U5R-4: the oodos patch's missing-library message says "OOFS.BIN needs oocc 1.0 or later" (and its comment "from
  oocc 1.0 on"); the patch applies to oodos 1e5ef26.
- More renames, for the 1.0 notes: `cc65.zip` is `oocc.zip`; `$(PREFIX)/share/doc/cc65` is
  `$(PREFIX)/share/doc/oocc`; the run816 and OO-2 configs are in cfg/ as well as lib/; cl65 adds no library for
  target none and takes `--data-model`.
- **The guard at 19e977e6c:** the libraries' 369 .s and 391 .o against main, 0 differ (lib/'s two run816 configs
  differ by their comment line, as before); the corpus from the branch's sources, 6,130 files with `-I include` and
  6,140 with `-t oodos`, 0 differ; oodos 1e5ef26 (main's build unpatched, the branch's with the patch): OOFS.BIN,
  ECHO.816 and CTEST.816 byte-identical, no warning, the library build's warnings main's.
- **The check:** "oocc ci (changed: asm diff free full irq large misc native oo2 oo2-lib oo2-s1 oodos oodos-ld65
  oodos-osh oodos-run oodos-suites pdclib ref run run816 split val) PASSED: 19e977e6c on aarch64"; native tests 74
  passed, the differential 2,000 and 500 agreed, 0 failed.

### Unit 5: questions for the owner

1. **CA65_INC's new name.** The plan named OOCC_HOME, OOCC_INC and LD65_*'s; ca65's own include variable needed one
   apart from cc65's OOCC_INC. Recommend: keep `OOCC_ASMINC`, after the folder it names.
2. **The 816 names inside the compiler.** 78 `n816_` functions (283 uses in 7 files) and RunOpt816, StepOn816,
   FitBranches816, N816HighRegs, FunctionArgList816 and the OOCC_OPT816_OFF variable keep "816". Recommend: a
   mechanical rename in its own small unit (n816_x to the plain name where no g_x exists, otherwise cg_x), guarded
   by the corpus's assembly; it is internal, so it can wait until after 1.0.
3. **cl65 can't link for target none.** `cl65 -C lib/run816.cfg hello.c lib/oocc.lib` fails, "Input file 'none.lib'
   not found": cl65 adds a library of the target's name (as main does). Recommend: cl65 adds no target library
   when the target is none, so a run816 program builds with one cl65 line; and cl65 passes `--data-model` to the
   compiler (today `-Wc --data-model,large`).
4. **The run816 and OO-2 configs live in lib/**, so ld65 doesn't find `-C run816.cfg` by name (oodos.cfg is in cfg/
   too). Recommend: install run816*.cfg and oo2*.cfg into cfg/ as well (lib/ keeps them), so `-C run816.cfg` works
   from a tree, an install or OOCC_HOME.
5. **`__CC65_STD__` and its `__CC65_STD_C89__`/`C99`/`CC65` values** still say cc65, as do `--standard cc65` and
   the zip targets' `cc65.zip`. Recommend: rename the macros to `__OOCC_STD__` and kin with OOCLib (unit 6), whose
   headers test them, and the zip name now or at 1.0; keep `--standard cc65` as the name of the dialect.
6. **The cc65 notice in merged files.** codegen.c carries cc65's full notice for its shared part; codeopt.c names
   RunOpt's cc65 origin in a line pointing at licenses/cc65_LICENSE, since RunOpt is a few lines oocc rewrote.
   Recommend: as done.

### Unit 5: the review, the questions, and the owner's answers (2026-12-08)

One round by a fresh read-only reviewer at 45c12708f: nothing critical or major (paths resolve as before from the
tree, an install and OOCC_HOME; the merged codegen.c/codeopt.c match main's assembly on 946 programs in four modes;
oodos's OOFS.BIN and 16 programs byte-identical with the patch). The owner: "as recommended".
- U5R-1 (codeopt.c lost cc65's full notice): fixed, the notice restored as in codegen.c.
- U5R-2 (getting-started.md:46 names lib/oodos.cfg; ld65 uses cfg/oodos.cfg): fixed.
- U5R-3 (HTML manuals install to share/doc/cc65): fixed, share/doc/oocc.
- U5R-4 (the oodos patch's missing-library message names an old commit): fixed in the patch.
- U5R-5 (the top-level Makefile's -C libsrc lines lost their alignment): fixed.
- Questions: 1 OOCC_ASMINC kept; 2 the internal n816_/…816 names wait for a small unit after 1.0; 3 cl65 adds no
  library for target none and passes --data-model to the compiler, with one test (main fails the same way);
  4 the run816 and OO-2 configs are installed into cfg/ as well; 5 cc65.zip is renamed now, the __CC65_STD__
  macros in unit 6, and `--standard cc65` keeps its name; 6 codegen.c as done, codeopt.c per U5R-1.

## Progress, unit 6 (branch fork/u6-ooclib, 2026-12-08)

Built; not yet reviewed or merged. PDCLib is OOCLib, internal names included, with no alias; the files oocc never
compiled are gone; `__CC65_STD__` is `__OOCC_STD__`. Against main dca9f4f62: 317 files, +3,902 -19,930 (most of it
the removed files and the renames).

**The renames, for the 1.0 notes.** Every name that changed:

| Was | Is |
|---|---|
| `__CC65_STD__`, `__CC65_STD_C89__`, `__CC65_STD_C99__`, `__CC65_STD_CC65__` | `__OOCC_STD__`, `__OOCC_STD_C89__`, `__OOCC_STD_C99__`, `__OOCC_STD_CC65__` (the same values; no alias). `--standard cc65` keeps its name |
| `include/pdclib/` (`_PDCLIB_config.h`, `_PDCLIB_internal.h`, `_PDCLIB_glue.h`, `_PDCLIB_lib_ext1.h`, `_PDCLIB_platform_errno.h`, `_PDCLIB_print.h`, `_PDCLIB_tzcode.h`) | `include/ooclib/` (`_OOCLIB_config.h` and so on) |
| the library's `_PDCLIB_*` names: its internal functions and data (e.g. `_PDCLIB_Exit`, `_PDCLIB_stdinit`, `_PDCLIB_errno_func`), macros (`_PDCLIB_EXTEND_STRING_H` and kin, `_PDCLIB_FREAD` ...), types and include guards | `_OOCLIB_*` |
| the library members `_PDCLIB_*.o` (`ar65 t`) | `_OOCLIB_*.o` |
| `PDCLIB_I18N` (the locale-path variable the config names; setlocale's use of it isn't compiled) | `OOCLIB_I18N` |
| `libsrc/pdclib/` (`functions/_PDCLIB/`, `platform/oocc/functions/_PDCLIB/`) | `libsrc/ooclib/` (`functions/_OOCLIB/`, ...) |
| `libsrc/pdclib/README-oocc.md` | `libsrc/ooclib/README.md`, OOCLib's README |
| `test/oocc/pdclib.sh` ("PDCLib's tests natively: ...") | `test/oocc/ooclib.sh` ("OOCLib's tests natively: ...") |
| `make -C libsrc pdclib-srcs`; libsrc/Makefile's `PDCLIB_OUT`, `PDCLIB_FLAGS` | `ooclib-srcs`; `OOCLIB_OUT`, `OOCLIB_FLAGS` |
| the ci step `pdclib` (ci/check.sh, ci/test-map.txt) | `ooclib` |

Unchanged: the C headers' names (`stdio.h` ...), the libraries' and configs' names, `licenses/PDCLib_LICENSE`,
PDCLib's URLs, and plans/ (the record).

**The commits:**
- 4f64633f6: `__CC65_STD*` to `__OOCC_STD*` in compile.c, assert.h, time.h, unistd.h, include/oocc's three,
  cc65.sgml, and test/corpus/val/lib_common_ctype.c, which is upstream cc65's test (updated to the new name; it and
  unistd.h gain the "Altered for oocc" line in place of a blank comment line).
- 03b3eac63: the files not compiled. Of PDCLib's 235 .c, 163 are built and 72 weren't; **68 removed**: functions/math
  (10), _dlmalloc (1), time (11), _tzcode (12), the bigint, fp, naive, print_fp, is_leap and seed helpers (22),
  stdlib's strtod, strtof, strtold, atoll, llabs, lldiv, strtoll, strtoull, ldiv, rand and srand (11), and
  inttypes' imaxdiv (1). memcpy.c, memmove.c, memset.c and memcmp.c **stay** (question 1): the library has
  them in assembly, but ooclib.sh runs their drivers (-DREGTEST) against it. With them went dlmalloc's patch,
  tzcode's Readme and PDCLib's 3rdPartySources.txt; licenses/PDCLib_LICENSE keeps tzcode's note (question 2) and
  drops dlmalloc's.
- 2c03749d8: the moves alone (186 git mv, R100), so `git log --follow` reaches every file; the tree doesn't build at
  this commit. Done with the content in one commit, five small headers lost git's rename detection.
- 9c845d160: the names inside 220 files (`_PDCLIB` to `_OOCLIB`, `PDCLIB_` to `OOCLIB_`, `pdclib/` to `ooclib/`,
  README-oocc.md to README.md, the step and script names); checked: each file is its parent's once those are
  mapped, no line count changes.
- 89f809b7e: 199 files say "Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc.":
  the 195 .c/.h with PDCLib's notice, _OOCLIB_config.h and the three case tables in test_support. The note is on
  the line that closes PDCLib's notice comment, so no line moves (tmpfile_s's assert() carries its line number, and
  the compiler's messages theirs); the three case tables, which had no header, gain a first line (only the drivers
  include them).
- 56fc973b6: OOCLib's README (what it is, Origins: PDCLib 38b588d, brought in by dd35bf073; its changes since: the
  names, the removal, then the existing sections, "Bugs fixed" unchanged); README.md and BRIEF.md name OOCLib.
- f606b311f: comments and docs that mean oocc's library say OOCLib; those meaning PDCLib upstream, or crediting it,
  still say PDCLib.
- d7a4dd68e: unit 5's oodos patch is doc/release/oodos-1.0-names.patch. OOCLib needs nothing more of it: oodos's
  origin/main 11b84c2 names no pdclib header and no `_PDCLIB_` name outside its plans' prose
  (hw/future/d2-switch.md mentions `_PDCLIB_Exit` and `_PDCLIB_stdinit`, which are `_OOCLIB_*` from 1.0).

**The guard** (main dca9f4f62 built from `git archive`; main's outputs read with `_PDCLIB` as `_OOCLIB`, `PDCLIB_`
as `OOCLIB_`, `pdclib` as `ooclib`, `__CC65_STD` as `__OOCC_STD`):
- The removed files: every library's member list (`ar65 t`, 6 archives: 189, 189, 23, 189, 189 and 192 members)
  identical to main's, and libwrk's 369 .s and 391 .o identical, before the renames: none was built.
- The libraries after the renames: 369 .s and 391 .o, lib/'s 11 files, the member lists: the same once mapped but
  tmpfile_s (.s and .o, both models), whose assert() string holds the expression and the file's path
  (`*_PDCLIB_errno_func()`, `pdclib/functions/stdio/tmpfile_s.c`): its bytes, decoded, are main's once mapped. The
  library build's 12 warnings the same once mapped (their paths). Each later commit against the one before: 0
  differ.
- The corpus (496 sources of test/oocc, oo2, oodos and corpus val, ref and misc, and S1's 25; small, small -O,
  large, large -O; assembly, messages and exit codes, version lines filtered), each tree's own sources: with
  `-I include` 6,130 files, without `-I` 6,130, and with `-t oodos` and no `-I` 6,140, 0 differ once mapped. 1,560 of
  the 1,962 .s name an `_OOCLIB_` symbol; no message or exit code differs at all: no compile names a renamed header
  or macro. The message classes that differ by the renames: the library build's warning paths, and ooclib.sh's
  result line.
- oodos (origin/main 11b84c2 with the patch, oofs 2e75c89, scratch XDG_CACHE_HOME, OOCC_PIN dca9f4f62 and
  d7a4dd68e): OOFS.BIN (226,387 bytes), ECHO.816 (8,292) and CTEST.816 (10,271) byte-identical; warnings.txt empty in
  both; the library build's 13 warnings the same once mapped.
- Run while building: ooclib (156 drivers passed, 11 listed, both models), run, misc, split (both models), val, ref,
  large, free (link and run), irq, oo2 lib, oodos ld65 and osh, and the differential at 50 seeds a model: all pass.
- `test_map.py check`: 1,670 paths, 99 rules.
- **The check:** `ci/check.sh changed` on arm64, once, at d7a4dd68e: "oocc ci (changed: diff free full large native
  oo2 ooclib oodos oodos-suites run run816 split val) PASSED: d7a4dd68e on aarch64"; native tests 74 passed, OOCLib's
  drivers 156, the differential 2,000 and 500 agreed, 0 failed.

**The review's fixes and the owner's answers** (341093cfc to 303288408, "as recommended"):
- Question 2 (341093cfc): `_OOCLIB_tzcode.h` went, with its include and the `#ifndef __OOCC__` block
  (`_OOCLIB_lclmem`, `_OOCLIB_gmtmem`, `_OOCLIB_tm`) in `_OOCLIB_stdinit.c`; licenses/PDCLib_LICENSE no longer
  carries tzcode's note, and with no third-party part of PDCLib left, the excerpt and its "three parts" heading
  went too (U6R-3). OOCLib's README says so.
- U6R-2 (a1199df83): BRIEF.md says the floating-point parts were removed in unit 6, and CF brings back what it needs.
- U6R-1 (303288408): doc/release/oodos-1.0-names.patch regenerated against oodos origin/main 8ffe22c (still its
  newest), with a header naming that base; `git apply --check` passes there. To be regenerated at the 1.0 pin move.
- U6R-4: question 3's list corrected below. The print_fp helpers in `_OOCLIB_print.h` are unconditional too (its
  only conditions are the include guard and two small blocks), so they stay in the list.
- **The guard at 303288408:** the libraries against main, the same as before (369 .s and 391 .o the same once
  mapped but tmpfile_s's assert() string, its bytes main's once mapped; the member lists the same), and against the
  commit before question 2's, a full rebuild, 0 differ, the 12 warnings the same; the corpus, 6,130 files with
  `-I include`, 6,130 without, 6,140 with `-t oodos`, 0 differ once mapped. oodos 8ffe22c: main dca9f4f62 on the
  unpatched tree can't build (cc65: "Unknown option: --native816"; unit 5 removed the old names, so it fails by
  design), so both builds used the patched tree: main dca9f4f62 and this branch at a1199df83 give OOFS.BIN
  (226,387 bytes), ECHO.816 (8,292) and CTEST.816 (10,271) byte-identical, warnings.txt empty, the library build's
  13 warnings the same once mapped.
- **The check:** "oocc ci (changed: diff free full large native oo2 ooclib oodos oodos-suites run run816 split val)
  PASSED: 303288408 on aarch64"; native tests 74 passed, OOCLib's drivers 156 (160 with -O), the differential 2,000
  and 500 agreed, 0 failed.

### Unit 6: questions for the owner

1. **72 or 68.** Four of the 72 files the library doesn't build, string/memcpy.c, memmove.c, memset.c and
   memcmp.c, hold the TEST drivers ooclib.sh runs against the assembly versions (-DREGTEST), and answer 7 keeps the
   drivers. Recommend: keep them, as done (68 removed).
2. **tzcode's leftovers.** `_OOCLIB_tzcode.h` stays: `_OOCLIB_stdinit.c` includes it, for a block under
   `#ifndef __OOCC__` that oocc never compiles (`_OOCLIB_lclmem`, `_OOCLIB_gmtmem`); licenses/PDCLib_LICENSE keeps
   tzcode's note for it. Recommend: a follow-up removes the dead block, the include, the header and the note,
   guarded by the libraries' assembly.
3. **Declarations of removed functions.** The headers still declare what went: most under the switches
   (`_OOCLIB_NO_FLOAT`, `_NO_LLONG`, `_NO_BIG_STRUCT_VALUE`), but some unconditionally: `_OOCLIB_print.h`'s bigint
   helpers (and its print_fp ones: its only conditions are the include guard and two small blocks), `_OOCLIB_seed`
   in stdlib.h, and `_OOCLIB_is_leap` in `_OOCLIB_internal.h`; `_OOCLIB_naive_*` are under `#ifndef
   _OOCLIB_NO_FLOAT` there (corrected after the review, U6R-4). Recommend: leave
   them for stage CF, which brings much of it back; a call links as a missing symbol, as before.
4. **PDCLib's own documents** (Readme.txt, Notes.txt, Internals.txt) stayed, and the rename reached
   Internals.txt's `_PDCLIB_` (now `_OOCLIB_`, as the code is). Recommend: as done.
5. **Prose inside the derived files** ("PDCLib internal logic", "TODO: PDCLib does not yet support locales") still
   says PDCLib: it is PDCLib's text, under its notice. Recommend: leave it.
6. **`_OOCLIB_platform_errno.h`** is oocc's own (no PDCLib notice), so it doesn't carry the derived-from line.
   Recommend: as done.
7. **The inert pragmas** (unit 3's B: register-vars, regvaraddr, inline-stdfuncs, allow-eager-inline, "unit 6 may
   decide") weren't in this unit's scope. Recommend: their own small change, or the post-1.0 internal-names unit.

### Unit 6: the review, the questions, and the owner's answers (2026-12-08)

One round by a fresh read-only reviewer at d112fb2a5: nothing critical or major (no live PDCLib name left; the 68
removed files in no build; the 40 headers preprocessed under each standard, model and target match main's once
mapped, #line numbers included; line numbers held; the README's history checked against git and upstream PDCLib).
The owner: "as recommended".
- U6R-1 (doc/release/oodos-1.0-names.patch does not apply to oodos origin/main 8ffe22c): fixed, regenerated against
  8ffe22c with its base named, and oodos's byte identity redone there. It is regenerated once more at 1.0.
- U6R-2 (BRIEF.md:148 says the floating-point parts are switched off, not removed): fixed.
- U6R-3 (licenses/PDCLib_LICENSE says "three parts" and lists one): fixed.
- U6R-4 (question 3's list overstated: only the bigint helpers and `_OOCLIB_seed` are unconditional): the plan's
  text corrected; the recommendation stands.
- Questions: 1 68 removed, the four mem*.c drivers kept; 2 the tzcode header, its include and its licence note
  removed in this unit (no oocc compile reads them); 3 the declarations wait for stage CF; 4, 5, 6 as done;
  7 the four inert pragmas go in the small unit after 1.0 with the internal "816" names.

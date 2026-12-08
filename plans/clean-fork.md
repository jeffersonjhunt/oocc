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
5. **Names and docs** (question 3): the environment variables, the install folder (share/cc65), and the user
   guide in markdown, the "getting started" page 1.0 needs.
6. **PDCLib, trimmed** (question 7). Its README-oocc.md becomes the record of what we took and changed.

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
3. **Names.** **Recommended:** the tools keep their names (cc65, ca65, ld65, ar65, cl65, od65) for 1.0, so oodos
   changes nothing. The things that say "cc65" become ours:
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
7. **PDCLib.** **Recommended:** remove the 72 files we don't compile. The floating-point stage (CF) brings back
   what it needs from PDCLib, with its record in README-oocc.md, rather than carrying it switched off as BRIEF.md
   says today.
   - dlmalloc's and tzcode's notes go with their code.
   - PDCLib's per-file TEST drivers stay: test/oocc/pdclib.sh runs them.
8. **Order.** **Recommended:** 1 (licence, version, banner, README), then 2 (dropping files), then 3 (the compiler),
   then 4 (assembler and linker), then 5 (names and docs) and 6 (PDCLib), then the 1.0 release.
   - Each unit is its own branch with its plan's questions where it has any.
   - oodos is told through you before unit 3, and again before unit 5, since that changes the environment
     variables and install folder.

Say "as recommended", or answer by number. The answers are recorded below, verbatim, before any code.

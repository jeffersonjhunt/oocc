oocc, the One Off C Compiler
============================

oocc is the C toolchain for the OO-2 and its operating system, OODOS 2.x. It compiles C to native 65816 code, and
assembles and links it, with its own C library.

**Status:** oocc 1.16.0 (2026-12-30, tag `oocc-1.16.0`), the native 65816 toolchain for the OO platforms; what has
changed since is in [changelog.d/](changelog.d/README.md), one file a change. Its Objective-C is a preview until
oocc 2.0.

- **A native 65816 code generator**, cc65's only one: native mode with 16-bit registers, calls by `JSL`/`RTL`,
  arguments and locals on the hardware stack, the compiler's registers on the direct page
  ([spec/abi-65816.md](spec/abi-65816.md)).
- **Two memory models:** MEDIUM, the default, data in one 64 KB bank with 16-bit pointers; and LARGE
  (`--model large`), data anywhere with 24-bit pointers. Code spans banks in both.
- **Two targets:** `none`, programs linked by a config you name (run816's, or the OO-2's `oo2.cfg` with
  `oo2-medium.lib` for images the ROM monitor calls); and `oodos`, programs for OODOS 2.x (`cl65 -t oodos`), which ld65
  writes as `.816` files, the format OODOS loads.
- **C89, and C99 in part:** `//` comments, declarations where statements go, `_Bool`, and (from 1.14) `long long`,
  64 bits, with its library; not yet floating point
  ([doc/guide/cc65.md](doc/guide/cc65.md), "What the compiler doesn't do").
- **A C library**, OOCLib, for each, from PDCLib, and a freestanding one in each model for an image with no startup
  code.

The tools keep cc65's names: cc65, ca65, ld65, ar65, cl65 and od65. Each one's `--version` says
`<tool> (oocc) 1.17.0 - Git <sha>`.

Building and testing
--------------------

```
make bin                     # the tools, into bin/
make lib                     # the native libraries, into lib/
```

`ci/check.sh` builds everything from the committed HEAD on local disk and runs every suite: oocc's own
(test/oocc, test/oo2, test/oodos) on the run816 65816 runner, the test corpus, and the assembler's and linker's
tests (test/asm, which `make test` runs too), and ends with each step's seconds. `ci/check.sh changed` runs only
the steps a branch's changes choose, by `ci/test-map.txt`, against Gitea's main (origin/main, fetched first);
`--list` shows the choice and stops. `ci/identity.sh <base>`, for a refactor, builds the base
and this tree, compares their libraries and the corpus compiled, assembled and linked, and lists the files changed
(its usage is at its top).

Documentation
-------------

- [CHANGELOG.md](CHANGELOG.md): each release; what has changed since the last is in
  [changelog.d/](changelog.d/README.md), one file a change.
  [The 1.0.0 release notes](https://github.com/jeffersonjhunt/oocc/blob/8fe07bbf7adac6787855db93dc7e9852999d0f93/doc/release/1.0.0.md) say what oocc supports, what is gone from cc65, the renames, and what
  a user of the earlier names (oodos) changes; they are also the Gitea release's notes for `oocc-1.0.0`. Later
  releases' notes are their tags' Gitea releases.
- [doc/release/PROCEDURE.md](doc/release/PROCEDURE.md): how a release is made.
- [doc/getting-started.md](doc/getting-started.md): building oocc, a first program for OODOS and for run816, the
  data models, where the libraries and configs are, and the environment variables.
- [doc/oodos.md](doc/oodos.md): C programs for OODOS 2.x.
- [doc/guide/](doc/guide/README.md): the user guide, a page for each tool (cc65, ca65, ld65, cl65, ar65 and
  od65) with every option, and the memory models, calling convention and libraries. `make install` puts it, with
  the two pages above and the files they link (this README, spec/, OOCLib's README and licenses/), in
  `share/doc/oocc`, laid out as in the source tree.
- [spec/](spec): the native calling convention and data models (abi-65816.md), and run816's host I/O.
- [doc/style.md](doc/style.md): how the sources are written.
- The project's brief and each stage's plan, its questions and the owner's answers were `BRIEF.md` and `plans/`,
  until planning moved to Gitea (2026-12-13): they are in git history and the oocs wiki's archive, and what's next is
  on the OOCS board.

Origins
-------

oocc is its own project, derived from others. Their licences and notices are in [licenses/](licenses); oocc's
own code is under the zlib licence ([LICENSE](LICENSE)).
[THIRD-PARTY.md](THIRD-PARTY.md) lists them in a table: what, from where, under which licence, in which folder.
The One Off names and logos (OOCC, OODOS and the rest) are trademarks of One Off Endeavors, LLC, not under any of
these licences: [TRADEMARKS.md](TRADEMARKS.md).

- **[cc65](https://github.com/cc65/cc65)** (zlib; [licenses/cc65_LICENSE](licenses/cc65_LICENSE)): oocc is a
  fork of cc65's master at commit 02647328e (2026-12-04), and keeps its history. From cc65 come the compiler's
  front end, the assembler, the linker and the other tools; oocc adds the 65816 code generator and optimiser, the
  `.816` output format and the targets. cc65 began as John R. Dunning's compiler
  ([licenses/cc65-Dunning_NOTICE](licenses/cc65-Dunning_NOTICE)), which Ullrich von Bassewitz moved to modern
  systems and largely rewrote, and which its team and contributors have kept up since. The files oocc changed keep
  cc65's notice and say they are altered for oocc.
- **[PDCLib](https://github.com/DevSolar/pdclib)**, the Public Domain C Library (CC0;
  [licenses/PDCLib_LICENSE](licenses/PDCLib_LICENSE)): OOCLib, oocc's C library, began as PDCLib at its commit 38b588d, configured and
  altered for the 65816 since ([libsrc/ooclib/README.md](libsrc/ooclib/README.md)). Each file derived from it says
  so.
- **The test corpus**, test/corpus/val, test/corpus/ref and test/corpus/misc, came with cc65. Among its programs
  are tests from [SDCC](https://sdcc.sourceforge.net/)'s regression suite, under the GPL
  ([licenses/SDCC-tests_LICENSE](licenses/SDCC-tests_LICENSE)), and from [lcc](https://github.com/drh/lcc)'s
  ([licenses/LCC-tests_LICENSE](licenses/LCC-tests_LICENSE)). They are test inputs, not part of what oocc ships.

cc65's 6502 platform libraries, its samples, configurations and headers for them, and the tools oocc doesn't ship
(sim65, da65, grc65, sp65, co65, chrcvt65) are gone, and so are the compiler's 6502 code generator, optimizer and
targets: it compiles for the 65816 alone, its targets none and oodos (a `none` link needs `-C <config>`, since cc65's none.cfg went with the 6502 targets).
ca65 and ld65 assemble and link for the 6502, 65C02 and W65C02 as well as the 65816, in the bin and o816 formats;
cc65's other CPUs, its o65 and xex formats and its 6502 targets went too.
What goes next is on the OOCS board on Gitea ([plans/clean-fork.md](https://github.com/jeffersonjhunt/oocc/blob/095fffe57958f3c05b60d977aff911e5ecd7b02e/plans/clean-fork.md) was its plan).

# Third-party material

Everything not listed here is the project's own, under [LICENSE](LICENSE) (zlib). The licences and notices of what
is listed are in [licenses/](licenses/); README.md's "Origins" says what came from each.

| What | From | Licence | Folder |
|---|---|---|---|
| cc65, of which oocc is a fork: the compiler's front end, the assembler, the linker and the other tools. The files oocc changed keep cc65's notice and say they are altered for oocc | [cc65/cc65](https://github.com/cc65/cc65), master at `02647328e` (2026-12-04), with its history | zlib ([cc65_LICENSE](licenses/cc65_LICENSE)), and John R. Dunning's notice for the compiler he began ([cc65-Dunning_NOTICE](licenses/cc65-Dunning_NOTICE)) | [`src/`](src/) (`cc65`, `ca65`, `ld65`, `ar65`, `od65`, `cl65`, `common`), and some of [`include/`](include/) and [`libsrc/`](libsrc/) |
| PDCLib, the start of OOCLib, oocc's C library. Each file derived from it says so | [DevSolar/pdclib](https://github.com/DevSolar/pdclib) `38b588d` | CC0 1.0 ([PDCLib_LICENSE](licenses/PDCLib_LICENSE), [COPYING.CC0](libsrc/ooclib/COPYING.CC0)) | [`libsrc/ooclib/`](libsrc/ooclib/) and [`include/`](include/) |
| Test programs from SDCC's regression tests, and OTCC's `otccex.c`, which came with cc65 (test inputs only; not shipped) | [SDCC](https://sdcc.sourceforge.net/), by way of cc65 | GNU GPL v2 ([SDCC-tests_LICENSE](licenses/SDCC-tests_LICENSE)) | [`test/corpus/`](test/corpus/) (`val`, `ref`) |
| Test programs from lcc's test suite, which came with cc65 (test inputs only; not shipped) | [drh/lcc](https://github.com/drh/lcc), by way of cc65 | lcc's notice ([LCC-tests_LICENSE](licenses/LCC-tests_LICENSE), [CPYRIGHT.LCC](test/corpus/CPYRIGHT.LCC)) | [`test/corpus/`](test/corpus/) (`val`, `ref`, `misc`) |

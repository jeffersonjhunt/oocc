# oocc's tests

- **oocc/**: the native 65816 suites (run.sh, val.sh, ref.sh, misc.sh, ooclib.sh, large/, free/, irq/, muldiv/,
  split.sh, diff.sh), run on run816 by ci/check.sh.
- **oo2/** and **oodos/**: the library under the OO-2's ROM monitor, and OODOS 2.x's programs (`cl65 -t oodos`).
- **corpus/**: the test programs that came with cc65 (val, ref and misc), which oocc keeps as its corpus
  ([plans/clean-fork.md](https://github.com/jeffersonjhunt/oocc/blob/095fffe57958f3c05b60d977aff911e5ecd7b02e/plans/clean-fork.md), answer 6), and isequal.c, which compares outputs. test/oocc/val.sh, ref.sh and misc.sh run
  them natively, and test/oodos/suites.sh as OODOS programs. Some of them are SDCC's (GPL,
  licenses/SDCC-tests_LICENSE) and lcc's (corpus/CPYRIGHT.LCC, licenses/LCC-tests_LICENSE): test inputs only.
- **asm/**: cc65's tests of ca65 and ld65 that need neither sim65 nor a 6502 library (asm/readme.txt);
  `make -C test/asm` runs them. ci/check.sh also runs asm/sourcedate.sh and asm/selectors/check.py, which that
  Makefile does not.

cc65's 6502 test folders (err, dasm, standard, standard_err, todo) and its runners for sim65 went in
[plans/clean-fork.md](https://github.com/jeffersonjhunt/oocc/blob/095fffe57958f3c05b60d977aff911e5ecd7b02e/plans/clean-fork.md)'s unit 2.

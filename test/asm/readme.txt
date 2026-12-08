Assembler Testcases
===================

oocc (plans/clean-fork.md, unit 2): cc65's ca65 and ld65 tests that need neither
sim65 nor a 6502 library. They link by asmtest.cfg, a copy of cc65's
cfg/none.cfg, without none.lib; "make -C test/asm" runs them all (ci/check.sh's
asm group). cc65's val and misc folders, which ran their programs on sim65, and
listing/080-sp-compat.s, which tested the 6502 library's 'sp', are gone.

cpudetect
---------

Tests the --cpu command line option of ca65/ld65.
Refer to cpudetect/readme.txt


opcodes
-------

Test of assembler opcodes for each CPU.
Refer to opcodes/readme.txt


err:
----

Used to test assembler errors. These tests MUST NOT assemble without error.


listing:
--------

This is the most versatile assembler test form, allowing control customizations,
reference tests for binary output, stdout and error text ouput, error tests,
listings, custom linker configuration, etc. as needed.
Refer to listing/readme.txt


scope-merge:
------------

Tests the --merge-scopes command line option, including scope fragments in
the same source file and in include files, enabling with .feature, nested
namespaces, scope sizes, and duplicate symbols.

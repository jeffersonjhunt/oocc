# Upstream cc65 bugs that oocc leaves as they are

Bugs found in upstream cc65's 6502 back end or front end while building oocc. The owner's ruling (2026-12-04):
the 6502 output stays as upstream has it; each bug is noted here. Where oocc's native 65816 back end gives the
right answer, that is said too.

| Found | Bug | 6502 | Native 65816 |
|---|---|---|---|
| 2026-12-04, C1(c) | The value of a compound assignment to a `signed char` isn't cut to 8 bits: with `signed char s = 100`, `r = (s *= 2)` gives `r = 200`. C gives the value stored in `s`, `-56`. | wrong, left as upstream has it | right since C1(b) (review F2); checked by `test/oocc/c/charops.c` 9 |
| 2026-12-04, C1(c) review F1 | A `long` constant plus a `char` local or static, constant first, is added in 16 bits: `-1L + c` with `c = 1` gives `0x10000`, `0x10000L + s` with `s = -1` gives `0x1FFFF`. The carry and the sign never reach the high word. A gap left by upstream's fix for the 16-bit case, [cc65 #3010](https://github.com/cc65/cc65/issues/3010) ([PR #3018](https://github.com/cc65/cc65/pull/3018), in oocc since its fork); no upstream report of the `long` case found. | wrong, left as upstream has it | right: the shortcut in `expr.c` (`parseadd`) is skipped natively when the constant is `long`; checked by `test/oocc/c/longops.c` 23-26 |
| 2026-12-04, C1(c) review F2 | `/=` and `%=` by a constant of a wider type are done in the target's type, not in the usual arithmetic conversions' type: with `int i = 1000`, `i /= 0x20000L` and `i /= 65536L` don't give 0, and `i %= 0x20000L` doesn't give 1000; `unsigned u /= 0x10000L` and `j /= 0x20000UL` (`j = -1000`, giving `0x7FFF`) go wrong too. A `long` variable on the right is handled correctly; only a constant is not. | wrong, left as upstream has it | right: `OpAssignArithmetic` (`assignment.c`) divides natively in the wider type; checked by `test/oocc/c/muldiv.c` 17 |

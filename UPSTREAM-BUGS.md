# Upstream cc65 bugs that oocc leaves as they are

Bugs found in upstream cc65's 6502 back end or front end while building oocc. The owner's ruling (2026-12-04):
the 6502 output stays as upstream has it; each bug is noted here. Where oocc's native 65816 back end gives the
right answer, that is said too.

| Found | Bug | 6502 | Native 65816 |
|---|---|---|---|
| 2026-12-04, C1(c) | The value of a compound assignment to a `signed char` isn't cut to 8 bits: with `signed char s = 100`, `r = (s *= 2)` gives `r = 200`. C gives the value stored in `s`, `-56`. | wrong, left as upstream has it | right since C1(b) (review F2); checked by `test/oocc/c/charops.c` 9 |

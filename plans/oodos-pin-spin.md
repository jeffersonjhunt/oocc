# oodos pin to a797e0e, and SPIN in the .816 cross-check — note

Tier `undeployed`, class `content` (tests only). The owner's "go", 2026-12-08. Branch `test/oodos-pin-spin`.

- **What moved.** util/run816/oodos.pin: 20d836ef3 to a797e0ec5 (oodos main, build 34, the pin oodos suggests).
  176 oodos commits; of what oocc reads, test/s1 is unchanged, mk816.py gains one header check (the reserved bytes
  +28 to +31 must be 0), os.h gains the S12f memory calls and more, and test/oo2/progs gains spin.s (hello.s and
  blkt.s changed too; prog1.cfg and prog816.cfg didn't).
- **Why.** SPIN (test/oo2/progs/spin.s) was left out of test/oodos/ld65.sh's mk816.py parity check
  (plans/o816-layouts.md) because the old pin predates it.
- **What changed with it.**
  - test/oodos/ld65.sh: SPIN joins HELLO, KEYS, CLK and BLKT, made as oodos's CMakeLists.txt does at the pin
    (`oo2_asm816(SPIN spin.s)`: prog1.cfg, no BUF), and byte-identical to mk816.py's.
  - test/oodos/osh.sh: PENDING (the six S12f names the old pin lacked) is empty; the pin's os.h has all 68.
  - Nothing else: s1.sh, run.sh and suites.sh pass unchanged (run.sh and suites.sh read only the oofs pin).
- **Suites run** (aarch64; ld65.sh, osh.sh, run.sh and suites.sh have no data-model switch; s1.sh in both):
  - test/oodos/ld65.sh: `OODOS .816 by ld65: 29 passed, 0 failed`
  - test/oodos/osh.sh: `osh: 68 macros shared with the pinned os.h, 0 pending`, `osh: 4 passed, 0 failed`
  - test/oo2/s1.sh: `oocc's S1 trial on the OO-2 (small model): passed`; OOCC_MODEL=large: `(large model): passed`
  - test/oodos/run.sh: `OODOS programs: 22 runs, COM1 the host's; SPLIT.816 4 code segments`
  - test/oodos/suites.sh (sample 1): `OODOS test/val programs: 281 passed, 0 failed, 30 not run (listed), 7 run as
    expected failures`, `OODOS test/ref programs: 54 passed, 0 failed, 7 not run (listed)`

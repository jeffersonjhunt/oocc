# Warnings for variables that are set but never read — plan

The owner asked (2026-12-07) why unused variables aren't omitted or flagged as gcc does, and then said: "yes, add it
after step 3 and tell oodos first". oodos then checked its kernel C (fs.c, cpm.c, ld.c) and OOFS's 22 library files
with gcc's `-Wunused-variable -Wunused-but-set-variable`, and found none. oodos's last note confirms it: "`int y =
2;` never read is silent" at abff4c2a. The owner's order puts this after the lean start (merged b8fa80071). Tier
`undeployed`, class `behaviour`. One branch (`feat/unused-warn`), both gates (x86-64 on the build host), and one adversarial
review.

## Today

cc65 warns only about a variable that is never mentioned at all. Any reference, a store included, counts as a use.
Measured at abff4c2a2, against gcc `-Wall -Wextra`:

| In a function | cc65 | gcc |
|---|---|---|
| `int a;` never mentioned | warns | warns |
| `int y = 2;` never read | — | warns (unused variable) |
| `int z; z = 3;` never read | — | warns (set but not used) |
| `int *ptr; ptr = &a;` never read | — | warns (set but not used) |
| `static int s = 4;` never read | — | warns (unused variable) |
| `static int t;` never mentioned | warns | warns |
| `int w = 1; w++;` never read again | — | — (`w++` reads `w`) |
| an unused parameter | warns | warns (`-Wextra`) |

Removing such variables is a separate matter, and needs nothing here. cc65 compiles in one pass, so the slot and
the store are already out when it learns a variable is never read. At `-O`, oocc's optimiser already drops the
dead stores it can see (UnreadPush, made safe for 8-bit pushes in the r0 stage). gcc keeps them too at `-O0`.

## The change

- **A variable's reads are tracked apart from its writes** (natively). A read is:
  - loading its value, including the read in `++`, `--` and compound assignment;
  - taking its address, which counts as a use, as gcc does;
  - its use in `sizeof`, which gcc counts as a use.

  A plain assignment or an initialiser is a write only.
- **Two warnings at the end of the variable's scope,** alongside cc65's existing check (symtab.c):
  - "Variable 'y' is set but never read", for a variable written but never read. This covers an initialiser or
    an assignment, a local or a `static` at file or block scope with internal linkage, whatever its type.
  - The existing "Variable 'a' is defined but never used", unchanged, for one never mentioned.
- **What stays silent:**
  - a `volatile` variable (its stores are effects);
  - a `const` one (cc65 already skips these);
  - one marked `__attribute__((unused))`;
  - an anonymous name;
  - `extern` declarations;
  - globals with external linkage.
- **A switch,** `-W -unused-set-var`, beside cc65's `unused-var`, to turn the new warning off.
- **The 6502 targets keep upstream's diagnostics** until the review after oocc 1.0. Their output is
  byte-identical.

## Checks

- **Must-warn cases,** in a new `test/oocc/err`-style warning check (each line gives exactly the expected warning):
  every row above that gcc flags. Also: a struct or array local only assigned; a block-scope `static` only
  initialised; a pointer only assigned an address.
- **Must-not-warn cases:**
  - `w++`, `w += 1`, `&v` passed or stored, `sizeof v`, a `volatile` local only written, `(void) v`;
  - a variable read only in asm (`%v`);
  - one read only in an unreachable branch, which still counts as read, as gcc does.
- **Seen to fail** against main.
- **Our own code:** every library (PDCLib, the runtime, oodos, OO-2), the test corpus, and the S1 programs
  (liboofs, mkfs) are built natively. Every new warning is listed.
  - Our own code (libsrc, test/oocc, test/oo2) is fixed where it is a real dead variable.
  - Upstream test files in test/val and test/ref keep theirs. A warning doesn't fail those suites.
  - PDCLib changes are recorded in its README-oocc.md.
- **No code changes:** generated code is byte-identical, natively and on the 6502, apart from sources we edit to
  remove a dead variable.

## For oodos (through the owner, before the merge)

oodos's kernel C and OOFS's files were clean under gcc's matching warnings, so nothing should change for them.
If their oocc build stops on warnings, the new switch turns it off.

## Questions for the owner

1. **Which cases warn.** **Recommended:** the same set as gcc `-Wall`, as in the table. That covers set-but-never-
   read and initialised-but-never-read, for locals and internal-linkage statics. `w++` counts as a read, as in
   gcc. oodos has already checked its code against exactly this set.
2. **On by default.** **Recommended:** yes, as cc65's existing unused-variable warning is, with the new switch to
   turn it off.

Say "as recommended", or answer by number. The answers are recorded below, verbatim, before any code.

## The owner's answers (2026-12-07)

"as recommended"

1. The same set as gcc `-Wall`: a variable initialised or assigned but never read, a local or an internal-linkage
   static, warns "Variable 'x' is set but never read". `w++`, compound assignment, `&v` and `sizeof v` count as
   reads.
2. On by default, as cc65's existing unused-variable warning is, with `-W -unused-set-var` to turn it off.

## Progress

1. **The warning.** commit e805c283a
   - Each symbol counts its reads (`SymEntry.Reads`), apart from `SC_REF`. Naming a variable in an expression
     (`Primary`) counts one, and asm's `%v`/`%o` one. A plain `=` takes it back when its left side lies in a
     variable named there and its own value is unused (an expression statement, a `for` clause): the expression
     carries the variable (`ExprDesc.StoreSym`) through `x`, `x.m` and `x[i]` of an array `x`, and loses it at `*`,
     `->`, a pointer's `[]`, `i[x]`, a call and every other operator. So `++`, `--`, `op=`, `&`, `sizeof`,
     `(void) v`, a read in unreachable code, `p->m = ` (reads `p`) and `x = x + 1` read; so does a used assignment's
     value, `if ((n = f ()) < 0)` and `c1 = c2 = g` (c2), as gcc. An initialiser and a plain assignment don't.
   - At the end of a scope, natively, a variable defined, referenced and never read warns "Variable 'x' is set but
     never read": a local, a block-scope `static`, or a file-scope `static` (the owner's answer 1; gcc warns the
     last of these only when it is never named at all). Silent: parameters, `extern`, external linkage, `volatile`
     and `const` (an array's element type too), anonymous names, and `__attribute__ ((unused))`. Upstream gives a
     local's attributes to no symbol, so `locals.c` counts an unused-marked local read (natively); cc65's "is
     defined but never used" stays upstream's for it.
   - `-W -unused-set-var` turns it off (on by default; doc/cc65.sgml). The 6502 targets: the counting changes no
     code and the warning is native only.
2. **The checks.** commit c122855d4: `test/oocc/err/unusedset.c` (must warn: each line marked `WARN`, file-scope
   statics `WARN-EOF`) and `unusedsetok.c` (must give no message), in `test/oocc/run.sh`; also none with
   `-W -unused-set-var`, nor for the 6502. Against main dad8af851, both models, plain and `-O`, it fails: no
   warning, and `-W -unused-set-var` refused. Every must-warn line matches gcc 14's `-Wall` but the file-scope
   statics; gcc also warns, where this stays silent by the answers, `volatile`, `const`, a parameter set, a
   static read only by asm's `%v` (gcc can't see it), and `1[a] = 2` (counted a read here, as `i[x]` loses the
   variable).
3. **What it finds.** Built natively with the branch's compiler against main's: the libraries (PDCLib, the
   runtime, oodos, OO-2, both models: 369 compiles), test/val, ref, misc, oocc (both models, plain and `-O`,
   large, free, irq, split, pdclib) and the S1 trial (liboofs, mkfs; both models).
   - libsrc, test/oo2, the S1 programs: none. gcc's `-Wunused-variable -Wunused-but-set-variable` agrees on
     libsrc/native816. No PDCLib change.
   - test/oocc: `c/asmoff.c` (`y`, a slot so that `x` isn't the lowest) and `c/unreadpush.c` (`charloc`'s `a`, `b`
     and `charsplit`'s `lo`, `hi`, pushed to test UnreadPush). Both are there on purpose, so kept.
   - test/val, test/ref, test/misc (upstream's, unchanged): bug2461 (ret ×23), cq81 (r04–r34, three functions),
     spill (r1–r11), cq4/cq26/cq626/cq72/cq757 (`s`, `s2`, `k`), decl-extern-shadow (`c`, `f`), incr, switch,
     goto (ref), cc65091022, strptr, yacc, yaccdbg (`yypvt`), bug2207 (`name`, `size`), sitest, lib_common_memmove, and file-scope statics only written
     (struct-anon2 `i2`, `l2`; bug1332-bitfield `v`; cc65150311 `n`). gcc flags all but those statics. The suites
     pass as on main, but test/misc/goto.c, whose messages misc.sh compares with upstream's goto.ref: eight new
     warnings. misc.sh compiles goto.c's message test with `-W -unused-set-var` (commit 62dc7ba27, narrowed to goto.c alone on review M2).
   - Warnings as errors: the 6502 library build (`-W error`, upstream's), test/oocc/free/run.sh, misc's bug1768
     (`-Werror`) and test/oodos/osh.sh (`cl65 -t oodos -W error`). None meets the new warning.
4. **No code changes.** Native: 2,824 compiles of the corpus and 369 of the libraries, main's compiler against the
   branch's, are the same but for the banner and `__FILE__`'s path (544 corpus files, each the same recompiled
   at one path, but four of pdclib.sh's generated `strlen_bad.c` in temporary folders, only their path strings
   differing). 6502: test/val, ref and misc, plain and `-Osir`, for sim6502 (808 compiles), and the c64,
   apple2enh and sim6502 libraries (486): the same output and messages.

## The review and the owner's answer (2026-12-07)

The adversarial review of 5054821b6 found no false positives (about 150 probes; oodos's kernel fs.c and cpm.c,
os.c, ld.c, the shell, its test programs and S1; OOFS's library at its pin: no new warnings, identical assembly), no
crashes and no code change. The owner: "as recommended".

- **M1 (accepted, a known difference from gcc):** an assignment in parentheses or on a comma's left, `(x = g);`,
  `(x = g), y;`, `b = (a = g, 3);`, doesn't warn where gcc does. The native `?:` fix (H1) treats a nested
  assignment's value as used; carrying the unused-ness further would risk false positives, which matter more to a
  build that treats warnings as errors.
- **M2 (fixed):** misc.sh turns the warning off for goto.c's message test alone, not all 14.
- **M3 (fixed):** the list above names yaccdbg and bug2207 too; gcc flags both.
- **M4 (accepted):** bitlong.c's existing upstream CHECK failure on the 6502 names expr.c's line, which any edit to
  expr.c moves.
- **M5 (accepted):** after an error on a variable, the new warning can follow for it; the build has failed already.


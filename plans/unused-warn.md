# Warnings for variables that are set but never read — plan

The owner asked (2026-12-07) why unused variables aren't omitted or flagged as gcc does, and then said: "yes, add it
after step 3 and tell oodos first". oodos then checked its kernel C (fs.c, cpm.c, ld.c) and OOFS's 22 library files
with gcc's `-Wunused-variable -Wunused-but-set-variable`, and found none. oodos's last note confirms it: "`int y =
2;` never read is silent" at abff4c2a. The owner's order puts this after the lean start (merged b8fa80071). Tier
`undeployed`, class `behaviour`. One branch (`feat/unused-warn`), both gates (x86-64 on ren), and one adversarial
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

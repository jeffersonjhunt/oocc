# The small clean-up unit after 1.0

Plan, 2026-12-08, on branch cleanup/after-1.0 off main 9cd17a761 (oocc 1.0.0). It gathers what the clean fork,
R0-R2 and their reviews left for after 1.0. Nothing here changes generated code: every compile's assembly stays the
same as 1.0.0's, and that is the guard.

## The items, and the facts behind them

1. **The internal "816" names** (clean fork unit 5, question 2). In src/cc65: 273 uses of `n816_` functions, and
   `StepOn816`, `N816HighRegs`, `N816_ArgSlot`, `N816_FirstInRegister`, `RunOpt816`, `RunSteps816`,
   `FitBranches816`, `FunctionArgList816(Open)`, `SIZEOF_FUNCPTR816`, `SIZEOF_DATAPTR816L`. The shared code
   generator's functions are `g_*` (codegen.h). One name is user-visible: the debugging variable `OOCC_OPT816_OFF`
   (codeopt.c, test/oocc/diff.sh), which turns optimizer steps off.
2. **Pragmas that do nothing** (unit 3 item B; R1 question 4; R1R-10). `align`, `allow-eager-inline`,
   `inline-stdfuncs`, `register-vars`, `regvaraddr` and `codesize` are accepted and ignored. An unknown pragma gives
   "Unknown pragma" as a warning (pragma.c). test/corpus/val/pragmas.c uses some of them.
3. **Pragmas and options refused natively** (R1 question 5). `--check-stack` and `#pragma check-stack` give an
   error in every function they cover; `#pragma wrapped-call` an error at each call of a wrapped function.
4. **`cc65 -t oodos --data-model small`** compiles small; the link then fails on the model mark (R1R-2). cl65
   always passes large for `-t oodos`.
5. **The memory model** (R1R-3, R1 open point 1). `cc65 -mm far` changes only comments and `.proc _f: far` in the
   output (checked: `near` and `far` differ in nothing else; `huge` is refused). Every call is `JSL` either way. cl65's
   `-mm` is read as `-m` (a map file named "m"); `--memory-model` now reaches the compiler only (R2).
6. **Style checks for markdown** (R1 question 2). ci/style's tab and trailing-space checks skip `.md`; the guide,
   the notes and the plans are markdown now.

## Questions for the owner

1. **The "816" names.** **Recommended:** `n816_x` becomes `g_x`, the code generator's prefix, now that it is the only
   generator (a clash with an existing `g_` name is reported, not guessed); the `...816`/`N816...` names lose the
   suffix or prefix (`RunOpt816` to `RunOpt`'s place, and so on); `OOCC_OPT816_OFF` becomes `OOCC_OPT_OFF`, with
   test/oocc/diff.sh and the docs. Mechanical, in a few commits, guarded by identical assembly.
2. **The pragmas that do nothing.** **Recommended:** remove them, so each gives the ordinary "Unknown pragma"
   warning; test/corpus/val/pragmas.c loses the lines that use them (the corpus is ours now). The guide's list goes.
3. **`--check-stack`, `#pragma check-stack` and `#pragma wrapped-call`.** **Recommended:** remove them: the option
   becomes "Unknown option", the pragmas "Unknown pragma". Their code paths go.
4. **`cc65 -t oodos` with the small model.** **Recommended:** an error at once ("-t oodos is the large data
   model"), so it never reaches the link; one must-fail check.
5. **The memory model.** **Recommended:** remove `--memory-model` and `-mm` from cc65 and cl65, since they change
   nothing but comments natively; ca65's `-mm` stays (it matters to hand-written assembly), and cl65 still passes
   it with `--asm-args`. The `__near__`/`__far__` function qualifiers are left as they are (a later question if
   ever). The alternative is to keep them and fix cl65's `-mm` parsing.
6. **Markdown in the style checks.** **Recommended:** add `.md` to the tab and trailing-space checks, fixing what
   they find (content only).
7. **The guard and the review.** **Recommended:** every compile's assembly identical to 1.0.0's (corpus, library,
   oodos's programs at the 1.0 names), the touched suites, one `ci/check.sh changed`; the user guide and notes
   updated for each removal; one adversarial review, since options and pragmas go.
8. **The version.** **Recommended:** no version change in this unit; the next release commit sets it (1.1.0, as
   options are removed; or 2.0.0 if you treat removals as breaking). Decided at that release.

Say "as recommended", or answer by number. The answers are recorded below, verbatim, before any code.

## The owner's answers (2026-12-08)

"as recommended"
1. `n816_x` becomes `g_x` (a clash reported, not guessed); the `...816`/`N816...` names lose the 816;
   `OOCC_OPT816_OFF` becomes `OOCC_OPT_OFF`, with test/oocc/diff.sh and the docs.
2. The six pragmas that do nothing are removed (the ordinary "Unknown pragma" warning); test/corpus/val/pragmas.c
   loses the lines that use them; the guide's list goes.
3. `--check-stack`, `#pragma check-stack` and `#pragma wrapped-call` are removed, with their code paths.
4. `cc65 -t oodos` with the small data model is an error at once, with one must-fail check.
5. `--memory-model` and `-mm` are removed from cc65 and cl65; ca65's `-mm` stays (cl65 passes it with
   `--asm-args`); `__near__`/`__far__` are left as they are.
6. `.md` joins the tab and trailing-space style checks, and what they find is fixed.
7. Every compile's assembly identical to 1.0.0's; the guide and notes updated; one `ci/check.sh changed`; one
   adversarial review.
8. No version change in this unit; the next release commit decides.

## Progress

Built on cleanup/after-1.0 from c728300ac, a commit an item (2026-12-08):

- be6de371f, answer 1: the internal names (table below) and `OOCC_OPT816_OFF` → `OOCC_OPT_OFF` (codeopt.c,
  test/oocc/diff.sh; no doc named it).
- be77a3660, answer 2: the pragmas `align`, `allow-eager-inline`, `inline-stdfuncs`, `register-vars`, `regvaraddr`
  and `codesize` removed, with the IntStacks only they set (InlineStdFuncs, EagerlyInlineFuncs, EnableRegVars,
  AllowRegVarAddr, DataAlignment) and IntPragma. `--codesize` (and `-Oi`) stays: it sets CodeSizeFactor, which
  defines `__OPT_i__`. test/corpus/val/pragmas.c lost the lines; it still names every remaining pragma.
- 6803eb10e, answer 3: `--check-stack` (cc65 and cl65), `#pragma check-stack` and `#pragma wrapped-call` removed,
  with CheckStack, g_stackcheck/g_cstackcheck, wrappedcall.c/h, the WrappedCall symbol fields, FD_CALL_WRAPPER and
  WRAPPED_CALL_USE_BANK. trampoline.c, trampoline-params.c and trampoline-varargs.c, wrapped-call's own tests and
  skipped natively, were removed with val.sh's list entry (now GOTO).
- 240ab6425, answer 4: `cc65 -t oodos` with `--data-model small`, in either order, stops: "-t oodos is the large
  data model: --data-model small can't be used with it" (the last --data-model given counts). One check in
  test/oocc/run.sh, both orders, the message and no output. `cl65 -t oodos` gives no --data-model, so is unchanged;
  `cl65 -t oodos --data-model small` now stops at the compiler.
- faabbe0f4, answer 5: `--memory-model` and `-mm` removed from cc65, `--memory-model` from cl65 (cl65 had no `-mm`:
  it reads `-mm` as `-m m` and still does); the compiler is always near. Nothing in libsrc/, test/, ci/ or oodos's
  build used them but run.sh's `cl65 --memory-model far` check (R2's), which went; no "Unknown option" check
  replaced it (the option table's ordinary refusal; nothing particular to guard).
- 7efec8eba, answer 6: ci/style's tabs.sh and spaces.sh read `.md` (not test/'s, like the other types). The 52
  tracked .md files had none; none relies on a two-space line break.
- 8fe07bbf7, answer 7's docs: doc/guide/cc65.md and cl65.md; doc/release/1.0.0.md's settled known limits each
  point, in a parenthesis, at **doc/release/next.md**, new: every user-visible change since 1.0.0, for the next
  release commit's notes (README links it).

**The renames** (src/cc65, and comments in four test/oocc tests):

| Was | Is |
|---|---|
| `n816_argframe_begin`, `_end`, `_put`; `n816_callind`, `n816_copy`, `n816_pullfirst`, `n816_tmpaddr`, `n816_tmpname`, `n816_todo` | `g_argframe_begin`, `_end`, `_put`; `g_callind`, `g_copy`, `g_pullfirst`, `g_tmpaddr`, `g_tmpname`, `g_todo` |
| `StepOn816`, `N816HighRegs`, `N816_ArgSlot`, `N816_FirstInRegister` | `StepOn`, `HighRegs`, `ArgSlot`, `FirstInRegister` |
| `RunSteps816`, `FitBranches816`, `FunctionArgList816`, `FunctionArgList816Open` | `RunSteps`, `FitBranches`, `FunctionArgList`, `FunctionArgListOpen` |
| `SIZEOF_FUNCPTR816`, `SIZEOF_DATAPTR816L` | `SIZEOF_FUNCPTR`, `SIZEOF_DATAPTRL` |
| `OOCC_OPT816_OFF` (the environment) | `OOCC_OPT_OFF` |

**Not renamed, for the owner** (folded since, by the owner's answers: "The fold: progress", below): the 58 `n816_x` whose `g_x` exists (each `g_x` is codegen.c's wrapper calling it;
17 of them have other callers too): n816_add, addaddr_local, addaddr_static, addeqind, addeqlocal, addeqstatic,
addlocal, addstatic, and, asl, asr, bneg, branch, call, com, dec, div, drop, enter, eq, falsejump, ge, getimmed,
getind, getlocal, getstatic, gt, inc, initauto, initstatic, lateadjustSP, le, leasp, leave, lt, mod, mul, ne, neg,
or, preamble, push, putind, putlocal, putstatic, regint, reglong, restore, save, space, sub, swap, switch, test,
tosint, toslong, truejump, xor; and `RunOpt816` (`RunOpt` exists, its only caller). The runtime helpers
`n816_mul16`, `udiv16`, `umod16`, `sdiv16`, `smod16` and their 32-bit kin are rt816.s's symbols, in the generated
code: they keep their names (renaming them would change every output).

**The guard** (oocc-1.0.0, 9cd17a761, built from `git archive` in scratch; against HEAD 8fe07bbf7, and the corpus
after each code commit):
- The libraries: libwrk's 369 .s and 391 .o and lib/'s 12 files, 0 differ (version lines filtered; objects
  compared section by section). The library builds' warnings the same (13 lines).
- The corpus: 1.0.0's 496 sources of test/oocc, oo2, oodos and corpus val, ref and misc, and S1's 25, in four modes
  (small, small -O, large, large -O; assembly, messages, exit codes): with `-I include` 6,130 files, with `-t
  oodos` 6,140. All the same but 1.0.0's pragmas.c and its three trampoline tests, in every mode, as the removals
  mean: pragmas.c's messages gain "Unknown pragma" for each removed pragma's 14 lines, and its assembly loses
  `.importzp _func` (the wrapped-call pragma had marked `func` referenced, and `#pragma zpsym ("func")` then
  imported it); trampoline*.c give "Unknown pragma 'wrapped-call'" warnings where they were errors, so exit 0 and
  write assembly (the tests are removed). The branch's own pragmas.c compiles silently but its note, and the four
  tests whose comments changed give 1.0.0's assembly.
- oodos origin/main 6f2701a with oofs 2e75c899a, built by its oocc.sh in a scratch copy with the 1.0 names (R2's
  patch; its fs/Makefile link-line hunk by hand, since that line now also links ldrel.o), XDG_CACHE_HOME in scratch:
  OOFS.BIN (226,387 bytes), ECHO.816 (8,292) and CTEST.816 (10,295) byte-identical between OOCC_PIN=9cd17a761 and
  8fe07bbf7; warnings.txt empty both ways; oocc's build warnings the same.
- Run while building: test/oocc/run.sh 77 (then 76, once the --memory-model check went) in small and large -O,
  val.sh 290 passed (20 listed not run), large/run.sh 45, all passing.
- **The check:** `ci/check.sh changed` on arm64 at 8fe07bbf7: "oocc ci (changed: diff large native oo2 oodos
  oodos-suites run split val) PASSED: 8fe07bbf7 on aarch64"; native tests 76 passed in each run, the differential
  2,000 agreed (seeds 1001-3000) and 500 in the large model (3001-3500), 0 failed. No remote gate.
- **Left:** the 58 clashing names and RunOpt816 (above), and answer 7's adversarial review.

### The renames' clashes: the owner's answers (2026-12-08)

"as recommended"
1. Each of the 58 `n816_x` with a `g_x` wrapper is folded into one `g_x`, the body moving into the wrapper's place;
   where signatures differ, the internal callers pass the extra argument. Guarded by identical assembly.
2. `RunOpt816`'s body is folded into `RunOpt`, its only caller.
3. The runtime helpers `n816_mul16` … `n816_smod32` keep their names: they are rt816.s symbols in every output.

### The fold: progress

Built on 6d47f0370, the owner's answers above (2026-12-08):

- 0a0d9ace7, 5624fbe12: the 53 `g_x` that only forwarded to `n816_x` are gone, and `n816_x` takes the name in
  place in codegen.c's native section, keeping its own comment (the wrapper's where it had none). By group: entry,
  exit, loads, stores, conversions and the add-variable ones (19); then the stack, call, operator, compare, jump,
  storage and switch ones (34). Internal callers and comments follow; codegen.h's n816_ declarations go, and the
  shared part's five sections they emptied. g_branch's comment, cc65's, no longer speaks of a CPU without BRA.
- 439532421: the five whose wrapper's signature differed. `n816_truejump` and `n816_falsejump` took the wrappers'
  signature (the flags unused, as before; nothing else called them, so no caller needed an extra argument).
  `n816_addeqlocal`, `n816_addeqstatic` and `n816_addeqind` each served two wrappers, `g_addeqx` and `g_subeqx`
  (Sub 0 or 1): they are now the static helpers `AddEqLocal`, `AddEqStatic` and `AddEqInd` (as `Logic`, `Shift` and
  `Compare` serve the operators), with `g_addeqx` and `g_subeqx` defined beside each. One definition per name; no
  wrapper is left that only forwards.
- 255d8af41: `RunOpt816`'s body is `RunOpt`'s; without -O, `RunOpt` calls `FitBranches` and returns first.
  codeopt.h loses `RunOpt816`.
- 6b5dec5a0: UPSTREAM-BUGS.md, two tests' comments and doc/release/next.md follow.

**The fold's renames:**

| Was | Is |
|---|---|
| `n816_x` for the 53 forwarding wrappers: preamble, enter, leave, getimmed, getstatic, getlocal, getind, leasp, putstatic, putlocal, putind, toslong, tosint, regint, reglong, addlocal, addstatic, addaddr_local, addaddr_static; push, call, space, drop, add, sub, and, or, xor, asl, asr, mul, div, mod, neg, com, bneg, eq, ne, lt, le, gt, ge, test, branch, inc, dec, save, restore, swap, initauto, initstatic, lateadjustSP, switch | `g_x` (the wrapper removed) |
| `n816_truejump (Label)`, `n816_falsejump (Label)` | `g_truejump (Flags, Label)`, `g_falsejump (Flags, Label)` (the wrappers' signature) |
| `n816_addeqlocal`, `n816_addeqstatic`, `n816_addeqind` (with Sub) | static `AddEqLocal`, `AddEqStatic`, `AddEqInd`; `g_addeqx`/`g_subeqx` call them |
| `RunOpt816` | `RunOpt` (folded) |

**What stays n816_:** the ten runtime helpers `n816_mul16`, `n816_udiv16`, `n816_umod16`, `n816_sdiv16`,
`n816_smod16` and `n816_mul32`, `n816_udiv32`, `n816_umod32`, `n816_sdiv32`, `n816_smod32` (answer 3): rt816.s's
symbols, named in the generated code (codegen.c's six Helper/LongHelper calls), so renaming them would change
every output. No other `n816_` identifier is left outside plans/ (the names remain in docs only as history:
doc/release/1.0.0.md, next.md).

**The guard** (oocc-1.0.0, 9cd17a761, as before; the corpus after each commit against the previous output, and
at 6b5dec5a0 against 1.0.0):
- The libraries: 369 .s, 391 .o and lib/'s 12 files, 0 differ; the build's warnings at the same 13 places.
- The corpus, four modes: 6,130 files with `-I include` and 6,140 with `-t oodos`, the same as 1.0.0's but the
  known differences (1.0.0's pragmas.c, its messages and its `.importzp _func`; the three trampoline tests).
- oodos (origin/main 6f2701a, oofs 2e75c899a, the same scratch copy): OOFS.BIN, ECHO.816 and CTEST.816
  byte-identical between OOCC_PIN=9cd17a761 and 6b5dec5a0; warnings.txt empty; oocc's build warnings the same.
- **The check:** `ci/check.sh changed` on arm64 at 6b5dec5a0: "oocc ci (changed: diff large native oo2 oodos
  oodos-suites run split val) PASSED: 6b5dec5a0 on aarch64"; native tests 76 passed in each run, the differential
  2,000 agreed (seeds 1001-3000) and 500 in the large model (3001-3500), 0 failed. No remote gate.
- **Left:** answer 7's adversarial review.

### The review (2026-12-08) and the owner's dispositions

One round by a fresh read-only reviewer at 7938606fd: no bug. The fold only removed forwarding wrappers; 2,700
fresh-seed compiles in six modes and 413 of 1.0.0's sources match 1.0.0 (but for pragmas.c and the trampoline
tests); every remaining pragma, with push/pop, matches 1.0.0. The owner: "as recommended".
- CU-1 (minor, guard): nothing checks that the remaining pragmas are still known (an unknown pragma only warns,
  so test/corpus/val/pragmas.c passes with one gone; shown by deleting zpsym and static-locals from the table), and
  its zpsym names a symbol nothing uses since wrapped-call went. Fixed: val fails if pragmas.c gives "Unknown
  pragma", and its zpsym names a symbol the file uses.
- CU-2 (nit): FitBranches made static; the unprefixed globals (HighRegs, ArgSlot, FirstInRegister) accepted.

### The review's fixes: progress

- 315b06a67, CU-1: test/oocc/val.sh fails a program whose build log says "Unknown pragma" (none in
  test/corpus/val uses one), so pragmas.c fails if any pragma it names leaves pragma.c's table. Its `#pragma
  zpsym` names `zz`, a variable main returns, so it has an effect again (`.exportzp _zz` for `.export`; ca65 warns
  the symbol is absolute, as natively it is). **Seen to fail:** a scratch build of HEAD with "zpsym" and
  "static_locals" removed from the table: val.sh gave "288 passed, 2 failed" (pragmas, at static_locals, and
  bug2151, at zpsym). Not committed.
- dfe923701, CU-2: FitBranches is static (RunOpt, in codeopt.c, is its only caller), out of codeopt.h.
- The corpus guard after both (1.0.0's sources, four modes): the same as before, the known differences only.
- **The check:** `ci/check.sh changed` on arm64 at dfe923701: "oocc ci (changed: diff large native oo2 oodos
  oodos-suites run split val) PASSED: dfe923701 on aarch64"; val 290 small and 285 large -O (and their other two
  runs), OODOS's val 281 passed, native tests 76 in each run, the differential 2,000 and 500 agreed, 0 failed.

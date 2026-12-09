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

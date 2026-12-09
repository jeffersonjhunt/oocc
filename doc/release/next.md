# Changes since 1.0.0

What has changed on main since the tag `oocc-1.0.0`, for the next release's notes (doc/release/PROCEDURE.md): the
next release commit takes this file as the start of `doc/release/<version>.md`. The version is decided then
(plans/cleanup-after-1.0.md, question 8). Generated code is unchanged: every compile's assembly is 1.0.0's.

## The clean-up after 1.0 (plans/cleanup-after-1.0.md)

**Removed options.** Each is now "Unknown option", and there are no aliases:

| Tool | Option | Why |
|---|---|---|
| cc65, cl65 | `--check-stack` | Refused natively: every function it covered was an error |
| cc65, cl65 | `--memory-model model` | Natively it changed only comments and `.proc _f: far`: every call is `JSL`, every return `RTL`, in either model; ca65 then refused the compiler's code in the far model. The compiler is always the near model |
| cc65 | `-mm model` | The same option's short form. (cl65 never had one: it read `-mm` as `-m m`, a map file named `m`, and still does.) ca65's `-mm` stays, for hand-written assembly; cl65 passes it with `-Wa -mm,far` |

`--codesize` and `-Oi` stay: they set the code size factor, which defines `__OPT_i__`.

**Removed pragmas.** Each now gives the ordinary warning "Unknown pragma" (`-W -unknown-pragma` silences it), and
its arguments are not read:

- accepted and ignored in 1.0.0, since what they controlled went with the 6502 back end: `align`,
  `allow-eager-inline`, `inline-stdfuncs`, `register-vars`, `regvaraddr`, and `codesize` (the factor was read once,
  before the file, so the pragma changed nothing; `--codesize` sets it);
- refused natively in 1.0.0: `check-stack` (an error in every function it covered) and `wrapped-call` (an error at
  each call of a wrapped function). A function `wrapped-call` named is now called directly; in 1.0.0 the call
  didn't compile. One side effect went with it: the pragma marked the function referenced, so a `#pragma zpsym` of
  an otherwise unused function no longer makes an `.importzp` for it.

Each pragma's underscore spelling (`check_stack`, `wrapped_call` ...) goes too.

**A new error.** `cc65 -t oodos` with `--data-model small`, before or after it, stops at once: "-t oodos is the
large data model: --data-model small can't be used with it". In 1.0.0, `-t oodos --data-model small` compiled in
the small model and the link with `oodos.lib` then failed on the model's mark, and `--data-model small -t oodos`
compiled in the large model without a word. The last `--data-model` given counts, so a later `--data-model large`
is accepted. `cl65 -t oodos` is unchanged (it gives the compiler no `--data-model`); `cl65 -t oodos --data-model
small` now stops at the compiler with that error.

**A renamed debugging variable.** `OOCC_OPT816_OFF`, which turns optimizer steps off by name, is `OOCC_OPT_OFF`.
The old name is not read.

**Inside the compiler** (not user-visible): the "816" names are gone (`StepOn`, `RunSteps`, `FitBranches`,
`FunctionArgList`, `SIZEOF_FUNCPTR` ...). The native code generator's `n816_x` functions are the `g_x` the front
end calls, each `g_x` that only forwarded to one folded into it, and the optimizer's `RunOpt816` is `RunOpt`
(plans/cleanup-after-1.0.md, Progress). The runtime helpers' names (`n816_mul16` ...) are symbols in the generated
code and stay.

**For oodos:** nothing to change. Its build uses none of the removed options or pragmas, and OOFS.BIN, ECHO.816
and CTEST.816 build byte-identical to 1.0.0's.

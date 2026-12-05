# C1(f): `test/misc` natively — plan

cc65's third test folder, which BRIEF's testing section names and C1's done condition didn't. Scope set by the
owner's answer 7 to C2's plan (plans/c2-oo2.md): "a small unit of its own, C1(f), before C2's code: those programs
natively against their `.ref`, the rest listed with reasons, in the gate." Tier `undeployed`, class `behaviour`
(a test script): one gate on both machines, one review round. No questions beyond that answer.

## What `test/misc` is (upstream's `test/misc/Makefile`), and what each does natively (2026-12-05, main 141df86b0)

| Kind (upstream's rule) | Files | Natively |
|---|---|---|
| run, output compared with its `.ref` | `limits` | matches |
| run, must exit 0 (with `--standard c89`, `-Werror`) | `bug1265`, `bug1768` | exit 0 |
| run, must not end | `endless` | run816 stops it at its `-x` limit (254) |
| cc65's messages compared with a `.ref` | `bug2515` (twice: c99 and default), `bug2637`, `bug2655`, `flow-*` (8), `goto` | all equal to the `.ref`, and to the 6502's |
| must fail to compile (upstream's FIXMEs and expected errors) | `bug2304-implicit-func`, `struct-by-value`, `sitest`, `pptest2` | fail, with the 6502's first error |
| must fail (computed goto, upstream's FIXMEs) | `bug1209-ind-goto-rev-2`, `-3`, `bug1211-ice-move-refs-2` | fail, but on the native back end's "can't compile a computed goto yet", not upstream's reason |

## The design

`test/oocc/misc.sh RUN816 BINDIR`, in `ci/check.sh` after `ref.sh`: each file by its kind, as upstream's rule says,
with `--native816`. A must-fail file passes only if the native compiler's first error is the 6502's, so a file that
fails natively for a reason of its own isn't counted. The three computed-goto files are listed, not run (C1(e)'s
answer 3 (ii)). Every file in `test/misc` must have a kind or a listing: a new one fails the run until it's placed.
Must-fail checks: a changed line in `limits`'s output is caught, and a message test with a line changed is caught.

## Progress (2026-12-05)

`test/oocc/misc.sh`, in the gate: 20 pass, 3 listed (computed goto). Seen to fail: a file in `test/misc` not placed
in the script; a must-fail file whose native error differs from the 6502's; a changed output line and a changed
message line (built into the script).

## Review round 1 (2026-12-05, at aa39947d8): the owner's disposition

> as recommended

- F1 (major) fixed: the message tests checked only cc65's messages, so a crash passed `bug2637` (its `.ref` is
  empty); now cc65's exit is checked as upstream's rule says (success, or for `bug2515` failure, never a crash).
  Seen to fail with a cc65 that crashes on `bug2637` and exits 139 on `goto`.
- F2 fixed: the message tests read the native headers (`-I include/native816`), which `bug2637` exists to check.
- F3 fixed: `endless` passes only if it timed out after printing "entering endless loop"; seen to fail when it hangs
  before.
- F4 fixed: the computed-goto files are compiled and must be refused with the native back end's computed-goto error.
- F5 fixed in part: a relative run816 path is made absolute; that a failed run's logs are removed is accepted, as in
  the other suites.

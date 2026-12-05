# C1(e2): run816's host I/O, `stdio` on files, and `test/ref` natively — plan

The second half of C1(e) (plans/c1e-libc.md, the owner's answers 1 and 4): run816 serves the native library's
system layer through a mailbox in RAM; `stdio` reaches files, stdin and stderr through it; and cc65's `test/ref`
runs natively in the gate, each program's output compared with the same program built by the host's gcc.

**Done when:** `test/ref` passes natively in run816 but for the programs this plan leaves out, each with its reason;
PDCLib's file drivers and `test/val`'s `remove` run in the gate; the 6502 runs keep passing. Tier `undeployed`,
class `behaviour`: one gate on arm64 and x86-64, one review round. No change to ooe-6502 (answer 4 (a)).

## What was found before planning (2026-12-04, at main efe86ef77)

`test/ref`'s 57 programs that build to run (the other 4 are its compile-error and warning tests, which compare
cc65's messages and stay with the 6502 runs), each compiled natively and run in run816 in a folder holding
`test/ref`'s input files, its standard output compared with gcc's (built with upstream's flags):

- **43 match gcc already.**
- **10 need files:** `cf`, `test_fgets`, `test_fputc`, `test_fputs`, `test_fread`, `test_fseek`, `test_rewind`
  read `cf.in`; `wf1` reads `wf1.in`; `yacc` and `yaccdbg` read `yacc.in`.
- **`test_gets`** calls `gets()`, which C11 removed and PDCLib leaves out; cc65's library has it.
- **`cvt`** converts between function and data pointers: left out under C1(e)'s answer 3 (iii).
- **`otccex`** stores a function's address in a `size_t` and calls through it (question 2).

ooe-6502's test API has no host-call hook, but `Rig::run(n)` runs any number of cycles and `peek_physical()` and
`poke_physical()` reach every bank, so run816 can serve a mailbox between short run slices, as answer 4 (a) has it.

## The design

**The mailbox**, 32 bytes at `$0F:FF00` (the top of bank 15, outside the image and C's bank 0):

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | `go`: the library sets it to 1 last; run816 clears it to 0 when the result is in |
| 1 | 1 | `op`: write, read, open, close, seek, remove, rename, time, args |
| 2 | 2 | `fd` (or the open mode) |
| 4 | 3 | `buf`: a 24-bit address (data is in bank 0; the 24 bits leave room for C4's large model) |
| 7 | 3 | `buf2`: a second name, for rename |
| 10 | 2 | `n`: a length |
| 12 | 4 | `off`: a seek offset; with `whence` in `fd`'s high byte |
| 16 | 4 | `result`: a count, a handle, a position or a time; -1 on failure |
| 20 | 2 | `err`: the errno to set on failure, in oocc's values (POSIX's, as `_PDCLIB_config.h` has them) |

The library's system layer (`libsrc/native816/sys/sys.c`, the calls `oocc_sys.h` already declares) writes the
fields, sets `go`, and spins reading it until it is 0. run816 runs in slices and, after each, serves a request if
`go` is set: it moves the bytes with `peek_physical`/`poke_physical`, does the work on the host, writes `result`
and `err`, and clears `go`. A short slice keeps the spinning short; its length is set from measured runs (a slice
costs run816 little; each request wastes half a slice of the CPU's time on average, counted against `-x`).
`spec/run816-hostio.md` documents the protocol; run816's self-test gains a request of each kind.

**What it serves:**
- fd 0, 1 and 2 are run816's stdin, stdout and stderr. stdout through the mailbox replaces the ACIA for C programs
  (the ACIA stays, for images without the library, such as run816's self-test); stderr goes to the host's stderr,
  so `test/ref`'s comparison of standard output works as upstream's does.
- Files: host files, by the names the program gives, opened in binary (question 1); at most 16 open at once.
- `time()`: the host's time; `args`: the program's arguments (question 3).
- An unknown op or a bad handle gives -1 and `EINVAL` or `EBADF`, never a crash.

**The library:** `sys.c` over the mailbox in place of the ACIA; PDCLib's `tmpfile()` and its glue's `remove()`,
`rename()` reach it; `time()` asks the host; `gets()` joins cc65's extensions (answer 6 of C1(e)); crt0 asks for
the arguments.

**Tests:**
- `test/oocc/ref.sh`: every `test/ref` program natively, but those listed with their reasons, in a work folder
  holding `test/ref`'s input files, each one's standard output compared with gcc's build of it (`isequal`, as
  upstream compares), stdin from `/dev/null`. An empty run fails; a must-fail check shows a wrong output is caught.
- `test/oocc/pdclib.sh` runs the file drivers (its `FILES` list goes); `test/oocc/val.sh` runs `remove`.
- `test/oocc/c`: a file round trip (write, seek, read back, rename, remove), stdin at its end, stderr apart from
  stdout, a request on a closed handle, and the arguments.
- run816's self-test: each op, and a request with `go` left set past the run's end.

**Risks:**
- Spinning's cost against the `-x` limits: measured, and the slice set from it.
- A program that writes into bank 15's last page breaks the protocol; the linker config keeps the image out of
  bank 15, and the spec says so.
- run816 now touches the host's files: the scripts run it in a work folder of their own (question 1).

## Questions for the owner (2026-12-04)

1. **Where a program's file names lead.**
   - (a) To the host's files, relative to run816's working directory, as sim65 does; the test scripts run each
     program in a work folder of their own, holding copies of the inputs, so nothing is written in the tree.
   - (b) Only inside a folder given to run816 (`--root DIR`); names outside it are refused.

   **Recommended: (a).** It is how cc65's own test runner behaves, and the scripts keep the writes in a work
   folder. (b) guards against programs that aren't ours, which run816 doesn't run; it can come with C2 if OODOS's
   emulation wants it.
2. **`otccex`** turns `&fact` into a `size_t` and calls through it. Natively a function pointer is 24 bits and
   `size_t` 16, so the bank is lost and the call goes astray (run816 traps).
   - (a) Leave it out under answer 3 (iii): a function's address through a data-sized integer is the same
     conversion by another road.
   - (b) Also make it an error natively: converting a function pointer to an integer narrower than 24 bits,
     as C1(d) made the conversion to a data pointer one. `otccex` is still left out.

   **Recommended: (a) now, and (b) as a warning** in C1(e2): the cast is legal C whose result is
   implementation-defined, so an error would refuse valid programs that never call through the result, but a
   warning names the bank lost.
3. **The program's arguments.** run816 passes the words after the image to `main` as `argv` (`argv[0]` the image's
   name), as sim65 does; crt0 asks for them with the `args` op.
   - (a) Yes, in C1(e2).
   - (b) Later; `argc` stays 0.

   **Recommended: (a).** About 40 lines, and `main(int argc, char **argv)` then means what it says; C2's OODOS
   loader will pass arguments the same way.

The answers are recorded verbatim below before code.

## The owner's answers (2026-12-04)

> as recommended

1. (a): file names lead to the host's files, relative to run816's working directory, as sim65's do; the test
   scripts run each program in a work folder of their own holding copies of the inputs.
2. (a): `otccex` is left out under answer 3 (iii); and natively, converting a function pointer to an integer
   narrower than 24 bits draws a warning.
3. (a): run816 passes the words after the image to `main` as `argv`, through the `args` op.

## The slice, measured (2026-12-04)

run816 built with each slice length; cycles of three file-heavy `test/ref` programs, and the suites' wall time
(the best of two, 16 jobs, arm64):

| Slice (cycles) | `wf1` | `test_fputc` | `ref.sh` | `pdclib.sh` | `val.sh` |
|---|---|---|---|---|---|
| 250 | 5.43 M | 1.29 M | 1.5 s | 3.5 s | 2.4 s |
| 1,000 | 5.46 M | 1.30 M | 1.5 s | 3.4 s | 2.3 s |
| **2,000** | 5.52 M | 1.32 M | 1.5 s | 3.4 s | 2.3 s |
| 20,000 | 6.70 M | 1.68 M | 1.7 s | 3.6 s | 2.3 s |
| 200,000 | 27.6 M | 6.40 M | fails | 9.3 s | 3.2 s |
| 1,000,000 (C1(e1)'s) | 131 M | 32.0 M | fails | 29.4 s | 7.0 s |

2,000: the spinning costs about 1,000 cycles a request, and a shorter slice saves nothing more in cycles or time.
At 200,000 and above, `ref.sh` fails: programs run past their `-x` limit while they spin.

## Progress (2026-12-04)

Built as designed: run816's mailbox (`spec/run816-hostio.md`), the system layer over it (`sys/host.s`,
`sys/sys.c`), argv from run816 (answer 3), the host's time, `tmpfile()`, `gets()`, and the warning of answer 2
(`test/oocc/err/fpint.c`).

- **`test/ref` natively: 54 of 61 pass** (`test/oocc/ref.sh`, in the gate); 7 listed: the 5 message tests, and
  `cvt` and `otccex` (answer 2).
- **PDCLib's drivers: 150 pass** (from 120): every file driver; 11 listed (tested elsewhere, 64-bit `intmax_t`,
  and the four stream-printf drivers whose `main()` is larger than a bank, for C3).
- **`test/val`: 287 pass** (`remove` joins); **native tests: 35**, with `fileio.c` and the arguments.
- run816's self-test gains `util/run816/test/hostio.s`: a request of each kind, without the library.

Found on the way, both fixed:
- PDCLib's `ftell()` was 65536 off for a stream with unwritten bytes where `size_t` is 16 bits
  (`README-oocc.md`); its `ftell` and `ungetc` drivers catch it.
- My own: run816 truncated a file opened for appending (PDCLib's `"a"` sets the write flag too); `fileio.c`
  caught it.

## Review round 1 (2026-12-04, at 9c2a49d50): the owner's disposition

> as recommended

- F1 (major) fixed: `fgetpos` counted buffered bytes as `int` plus the unsigned `ungetidx`, 65533 off after a
  write, as `ftell` did; counted in `long`, and `fseek`'s `SEEK_CUR` line likewise; `fileio.c` checks it.
- F2 fixed: arguments that don't fit the program's buffer stop run816 with a message and exit 255; `_oocc_args`
  leaves `errno` 0 on that path.
- F3 fixed: `tmpnam` returns NULL when `tmpfile` fails (a PDCLib bug, `README-oocc.md`).
- F4 fixed in part: `tmpfile` takes a name it can't open for any reason as taken; that it isn't atomic across two
  run816s in one folder is documented.
- F5 fixed: `ref.sh` fails a program whose gcc reference exits nonzero.
- F6 fixed: `run.sh` runs each test in a folder of its own.
- F7 accepted: the function-pointer warning has no `-W` switch; a cast through `long` silences it.

F1's new check in `fileio.c` then found `fsetpos` left an update stream's read/write state and the end-of-file
flag as they were (a PDCLib bug: glibc reads on); taken to the owner, who answered:

> fix fsetpos

`fsetpos` now clears both, as `fseek` does (`README-oocc.md`).

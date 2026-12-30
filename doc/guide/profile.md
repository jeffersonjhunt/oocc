# Profiling: where the cycles and bytes go

`util/profile/ooprof.py` says where a program's cycles go, by function and by C line, with the assembly oocc
generated for each line; where its bytes go; and whether a change made it faster or smaller without changing what it
does. It is for an agent (or a person) making a program, the library or the compiler's output smaller and faster.

The cycles are counted exactly, not sampled: ooe-6502's cycle profiler (its `CycleProfiler`, ooe-6502 issue 33)
watches every bus cycle of a run and writes a profile file, and ooprof reads it with the files ld65 writes. The
counting costs the program nothing.

## What it reads

A run's files share a stem: `prog.prof`, `prog.dbg`, `prog.lbl`, `prog.map`, `prog.out`. `report prog` (or
`report prog.prof`) finds them all. `--prof`, `--dbg`, `--labels` and `--map` name a file each instead.

| File | Made by | Needed for |
|---|---|---|
| `prog.prof` | the run (ooe-6502's profile, its docs/PROFILE.md, version 1) | `report`, `diff`, `hot-sequences` |
| `prog.dbg` | `ld65 --dbgfile prog.dbg`, with `-g` to cc65 and ca65 | C functions and lines, assembly, bytes; `size` and `hot-sequences` need it |
| `prog.lbl` | `ld65 -Ln prog.lbl` | names for the library's functions |
| `prog.map` | `ld65 -m prog.map` | which module each address is in, so the library's code is named correctly |
| `prog.out` | the program's output, as the run saved it | `diff`: two runs are compared only when these are the same |

Build a program to profile with `-g` and the three ld65 files:

```sh
cl65 -g -O -C run816.cfg -Wl --dbgfile,prog.dbg -Ln prog.lbl -m prog.map -o prog.bin prog.c oocc-medium.lib
```

The `.prof` and `.out` come from running it under the profiler, in run816:

```sh
run816 --profile prog.prof prog.bin > prog.out
```

The run prints, exits and counts (`-c`) as it does without `--profile`, and the same program with the same input
writes the same profile. A profile made another way (a test API `Rig` with the profiler on it) works the same.

**Host waits.** run816 serves a program's files and console between 2,000-cycle slices, and the program spins until
then (spec/run816-hostio.md), so a request costs whatever is left of the slice, not anything the code does. run816
counts those cycles, from the write that sets the mailbox's `go` byte to the first read that finds it clear, and
gives them apart: a `hostwait CYCLES REQUESTS` line after the profile's header, and a `W ADDRESS CYCLES` line for
each instruction they fell in, after the rest. They stay in the instructions' cycles, so the totals still add up;
`report` says how many there were, and `diff` leaves them out of its totals and its functions. An interrupt taken
during a wait (`--irq`) is counted in it.

## Under OODOS

A `.816` program (built with `cl65 -t oodos -g` and the three ld65 files) is profiled as it really runs, on the
emulated OO-2 under OODOS, by the OODOS test harness (test/oodos/harness.cpp, `oodosrun`). `-p` profiles the first
program on the runner's list from its start to its exit line:

```sh
oodosrun -d VOLDIR -p prog.prof -l "$(sh ci/fetch-card.sh --labels)" KIT CARD VOLUME STACK
```

`-d VOLDIR` holds the program's `.816` as the list names it, and `-l` is the card's OODOS labels (`BOOT.lbl`).
They aren't published with the card, so `ci/fetch-card.sh --labels` builds the card's kernel again, from the oodos
commit `test/oodos/card-src.pin` names, with this tree's ca65 and ld65, and checks that it is the card's `BOOT.BIN`
byte for byte. test/oodos/run.sh shows the rest: the kit, the card, and a volume made with the runner and a `LIST.TXT`.
stderr gets `profile: N cycles: LINE`, the machine's cycles from the program's start to its exit line, which is the
profile's total, and the split below. Save what the program printed as `prog.out`, for `diff`.

**Where the program was loaded.** OODOS's loader gives each segment its own run of pages, owned by the program's
ID. The harness finds each segment's run in the page allocator's table (`m_runs`, through `BOOT.lbl`) by the run's
length and the segment's bytes from the file. It writes a `segment N ADDRESS BYTES FOFF FSIZE` line for each, and
`report` moves the program's symbols there, so a profile under OODOS needs the program's `.dbg`. And a `stack ADDRESS
BYTES` line, the program's own stack: in LARGE, `memcpy`, `memmove` and `memset` build a block-move stub there and
run it (libsrc/string/farmove.inc), and `report` lists that code as `(block-move stubs on the stack)`. A function's
`address` is where it ran. A helper with no symbol is named by its address at the link, the same wherever the
program was loaded, so two runs compare by function.

**Whose cycles.** The harness follows the process that is running (OODOS's `PC_CUR`). It gives every cycle to one
of five: **the program** (its process in its own code, its stubs on its stack among it), **OODOS on its behalf** (its process in OODOS's code: its
calls, the file system, a switch away), **interrupts** (from the entry to the RTI, a switch made there included),
**other processes**, and **idle**. DMA's cycles go with the instruction they were taken from. These come in a
`split PROGRAM OODOS INTERRUPTS OTHER IDLE` line, which adds up to `total` (`report` refuses a profile where it
doesn't), and a `process ID` line. Each instruction with some cycles not the program's own (interrupts', other
processes', idle's) gets an `N ADDRESS CYCLES` line. `report` gives the split. `diff` leaves the last three out
of its totals and its functions, as it does host waits.

**Calls.** OODOS changes stacks at every call, interrupt and switch, and ooe-6502's profiler follows only one stack,
so the harness counts calls itself. The program's calls are followed on its own stack and on its kernel stack, and
kept while other processes run. Their inclusive cycles are the program's and OODOS's on its behalf: not interrupts',
other processes' or DMA's. An interrupt is counted from its vector to its RTI. These are the profile's `C`, `X` and
`interrupt` lines. `report --os-labels "$(sh ci/fetch-card.sh --labels)"` names OODOS's own code too. Without it,
OODOS's code is listed as `(no symbol)`.

**The heap.** `-m` (it needs `-l`, not `-p` or `-d`) gives the most memory each program on the list held from
`MEM_ALLOC` at once, from its start to its exit line, as `MEM_INFO` counts it (its blocks' pages, not its segments
or its stack):

```sh
oodosrun -m -l "$(sh ci/fetch-card.sh --labels)" KIT CARD VOLUME STACK
```

stderr gets `heap: N pages (B bytes) at most, in K blocks at most: LINE` for each run. The harness reads it from
outside: whenever OODOS has written to the page allocator's table, it sums the program's `MF_PROG` runs there at the
next instruction the program fetches from its own code. Nothing is linked into the program and nothing is called,
so a run takes the same cycles measured or not. `-m` and `-p` may be given together.

**A program that reads the keyboard.** `-k SCRIPT` types keys on the USB card's keyboard, each line at its time on
the machine's clock: `wait MS`, `key [MOD+]...USAGE` (a key by its HID usage in hex, modifiers held around it:
`key E2+09` is Alt+F), `type TEXT` and `screen` (the screen's text to stderr, to see where the script has got to).
**`-k` needs `-t`** (oocc#271): the keys go to `-t LINE`'s program, on the main screen's terminal, from when LINE is
seen typed. From OODOS 2.13 a program on COM1's terminal, where the list's programs run, can't take the keyboard
(`IN_OPEN` gives `E_UNSUPP`), so the list's programs would get none, and `-k` without `-t` is refused before anything
runs. The same script gives the same run, cycle for cycle (test/oodos/harness.cpp says the rest; test/oodos/profile.sh
types a line to KEYS.816 this way):

```sh
oodosrun -d VOLDIR -t T:/PROG.816 -k keys.txt KIT CARD VOLUME STACK
```

`-p` and `-m` measure the list's programs, not `-t`'s, so on the pinned card a program that takes the keyboard for
itself, such as EDIT or Basic's IDE on D-Flat, can be driven by a script but not profiled.

**Repeatability.** oodosrun starts each boot's clock at 2026-12-04 12:00:00, 0 ms into the second, and the clock
runs on the machine's cycles from there (oocc#59). OODOS and the programs read it (its second's tick, a file's time),
so with the host's time a run's cycles moved a little from run to run; with the fixed start the same run counts the
same cycles every time, its profile and heap with them. A program that prints the date sees that one. `util/selfhost/cc65-oo2.sh`
reports each step's heap this way.

## The commands

```sh
python3 util/profile/ooprof.py report prog             # the top 20 functions and C lines, with their assembly
python3 util/profile/ooprof.py report prog --all       # every function and line
python3 util/profile/ooprof.py size prog               # bytes by function and C line: no run needed
python3 util/profile/ooprof.py diff before after       # two builds' runs: cycles and bytes, if the output matches
python3 util/profile/ooprof.py hot-sequences prog      # the costliest 2- to 6-instruction sequences
```

Each takes `--top N` (default 20), `--all`, and `--json`.

**`report`** lists the functions by the cycles spent in their own code, with their share of the run, their bytes,
how often they were called and their inclusive cycles (with what they call; a recursion counted once), then two rows
for the cycles that are no function's: the interrupt and reset entries, and DMA. The rows always add up to the
profile's total, exactly: `report` refuses a profile whose lines don't. Then the C lines by cycles, each with the
instructions generated for it, their cycles and how often each ran.

**Who owns an address.** A C function's bytes are its own (the debug file's scope). Other code is a module's (the
map's), and in the module the nearest exported label or the nearest address the profile saw called. So a runtime
helper with no exported name, such as `rt816.s`'s divide behind both `n816_udiv32` and `n816_umod32`, is listed on
its own as `(no symbol) $020F68 in rt816.o`, and not charged to the exported label before it. Code in no module (the
run816 ROM's) is listed as `(no symbol) bank $00`. Nothing is dropped. Under `-O`, a small static function inlined
at its calls (oocc#126) is its callers' cycles, on its own source lines, and has no row when no copy of it is left.

**`size`** needs only the `.dbg` (and the `.map` and `.lbl` for the library): the bytes in the image, each
segment's, each function's and each C line's.

**`diff A B`** compares two runs of the same program built two ways. If their `.out` files differ it says so and
exits with 2: a change that alters the output is wrong, whatever the cycles say. A run with no `.out` can't be
compared (exit 1). Otherwise it gives the total cycles and image bytes of each, and each function whose cycles or
bytes changed, by the size of the change.

**`hot-sequences`** finds straight-line runs of instructions (each one's next is the one after its bytes, and they
ran equally often) in code with assembly lines in the `.dbg` (the program's own modules: the library has none), and
ranks every window of 2 to 6 instructions, summed over the places it occurs, by cycles. `--mnemonics` groups by the
mnemonics alone. It is where to look for a peephole pattern the optimizer could rewrite (oocc issue 54). Windows
overlap, so a sequence's figure is not a share of the run.

## The loop, for an agent

1. **Profile.** Build with `-g` and the ld65 files, run under the profiler, and `report --json`. Start from the
   functions and C lines with the largest share.
2. **Change one thing.** One function, one line, one optimizer step or one library routine. Keep the old build's
   files under another stem.
3. **`diff old new`.** If it exits with 2 the output changed: the change is wrong; undo it. If the cycles or bytes
   went the wrong way, undo it.
4. **Keep it only if the output matches and the numbers improved.** Then go back to 1 with the new build.

Judge a compiler or library change over more than one program: a change that helps one and costs others is no gain
(the benchmark set, below). Never change a program's output, or a test, to make a number better.

## Benchmarks

`util/bench/bench.py` runs oocc's benchmark set and says what it costs. Run it from a tree with `make bin lib` done;
it builds what it measures in a work folder of its own (`--keep` keeps it) and writes nothing in the tree but the
ledger. Neither command is in the gate: they report, and never fail on a figure.

**The set.** Programs from `test/corpus`, each built with `-O` and run in run816, in MEDIUM and in LARGE: `8q`,
`cf`, `dijkstra`, `mandel`, `pr1220`, `sort`, `switch2` and `yacc` from `ref/`, and `lib_common_malloc` from `val/`
(MEDIUM alone: in LARGE its `malloc (61000)` succeeds, as test/oocc/val.sh expects). Two kernels from
`util/bench/kernels`, built and run the same way (oocc#108), written from One Off Doom's description of DOOM's hot
loops: `column`, a textured column drawn through a colour map (a far pointer indexed, a 32-bit step, a `count--`
loop), and `mulmid`, a 16.16 multiply built from the products of 16-bit halves. Each is also built by the host's C
compiler (`HOSTCC`) and run there, and must print what it printed in run816: its results are the host's arithmetic.
`mulmid` checks each product against the host's 64-bit arithmetic there too. And oocc's own tools as OODOS
programs, built by src/oodos-tools.sh and run on the emulated OO-2 under the pinned card (`oodosrun -p`): CC65.816
compiling `test/corpus/ref/yacc.c` without `-O`, CA65.816 assembling the host's `yacc.s` (`-t oodos -O`), and
LD65.816 linking its `yacc.o` with `lib/oodos.lib`. And what users of OODOS wait on (oocc#34): two of the shell's
commands, `DIR` listing the volume's `include/` (`-S -O:N`: every folder, sorted by name) and `COPY` copying it
whole, and OOFS.BIN, the file system that does most of COPY's work. These three are built by this tree's tools, with
oodos's own Makefiles, from oodos's sources at the card's commit (`test/oodos/card-src.pin`, so that they run on the
card's kernel), and every OODOS program in the set runs on a copy of the card with that OOFS.BIN in place of its own.
A few more programs are in the set and kept out of this guide: they check that a change helps beyond the programs it
was tuned on. Don't tune to them.

For each program and model it gives:

- **cycles:** in run816, the profile's total less its host waits; under OODOS, the program's own and OODOS's on its
  behalf. Both as `diff` counts them. Both are the same every run: oodosrun starts the OO-2's clock at a fixed
  time, not the host's (oocc#59), since OODOS and the programs read it.
- **bytes:** the program's segments in its link map, code, read-only data and data (BSS left out), the library's
  included.
- **output:** a short hash of what the program printed (under OODOS, of the file it wrote; an object's without the
  times in it; DIR's, what it printed; COPY's, what it printed and the files it wrote), so that a change to what it
  does shows. The tools' banners (their version and commit, in cc65's output and an object's options) and the
  tree's path (a program that prints its `__FILE__`) are left out: they change with the commit and the checkout.

OOFS.BIN's entry, `OOFS.BIN@oodos`, is a share of the OODOS programs': the cycles spent in its code over all their
runs, its segments' bytes, and a hash of their outputs.

**The ledger.** `util/bench/bench.py ledger` runs the set and rewrites `util/bench/ledger.json`, an entry a line
(`8q@medium`, `CC65.816@oodos`), sorted, and prints what moved. Its diff is the review: run it on a branch that
changes the compiler or the library and commit the new ledger with the change. A program that fails to build or
run is said and its entry left as it was.

**Like for like.** Two ledgers compare only if the same compiler and sources give the same figures wherever the tree
is. They do because nothing the set's programs read names a folder (oocc#166). `make lib` gives ca65 the libraries'
`asminc/` by a path relative to `libsrc/` (`-I ../asminc`), and the bench assembles its `yacc.s` with `-I asminc`,
so every object names `longbranch.mac` the same in any folder. Found in ca65's own `asminc/`, it would be named by
the tree's full path, and LD65.816, which reads every name in `yacc.o` and `lib/oodos.lib`, would spend more cycles
in a deeper folder (139,177 apart between two trees, before oocc#166). And the bench compiles each run816 program in
the tree, given its source by a path relative to it, so a program's `__FILE__` (`test/corpus/val/unittest.h` prints
it) is the same in any folder too. Anything new the set reads or compiles must name its files by relative paths.

**The steps' scores.** `util/bench/bench.py scores` builds the set once with every optimizer step on, and once with
each step off in turn (`OOCC_OPT_OFF`: every step `StepOn()` names in src/cc65, the libraries, the OODOS tools, the
commands and OOFS.BIN rebuilt with it off), and prints a table of what each step gains: the set's cycles and bytes
with it off less with it on, so a positive figure is what the step saves, by MEDIUM, LARGE, OODOS, OOFS.BIN (apart:
it is in the OODOS programs' figures already) and the held-out programs. A step whose programs print something else
when it's off is said. `--steps A,B` scores those alone, `--no-oodos` leaves the OODOS
programs out (they take most of the time), `-j N` sets the parallel jobs. Run it by hand at each release.

## The JSON

Every command's `--json` is one object with `kind` (`report`, `size`, `diff`, `hot-sequences`) and `version`, now
**1**. Fields are only added within a version; a version change means a field changed or went. Addresses are six hex
digits, as in the profile. `share` is a fraction of the run's total (0.25 for a quarter). By default each list has the
top 20 entries (`--top N`, `--all`); `*_all` says how many there are.

`report`:

| Field | Meaning |
|---|---|
| `run`, `cpu` | the run's stem and its CPU |
| `total` | the profile's total cycles |
| `instructions`, `entry`, `dma` | of `total`: the instructions' cycles, the interrupt and reset entries', DMA's; the three add up to `total` |
| `interrupt` | of `total`, the cycles inside interrupts (their entries and handlers) |
| `no_symbol` | of `instructions`, the cycles in code with no symbol |
| `c_lines` | of `instructions`, the cycles in code with a C line |
| `irqoff` | the longest stretch with interrupts off: `cycles`, `from`, `to` (null: to the end) |
| `hostwait` | run816's host waits, in `instructions`: `cycles`, `requests` (null: the profile gives none) |
| `oodos` | under OODOS, the split: `program`, `oodos`, `interrupts`, `other`, `idle` (they add up to `total`), and `process`, its ID (null: not under OODOS) |
| `functions` | by own cycles: `name`, `address`, `symbol` (false for code with no symbol), `module`, `file` and `line` (a C function's), `bytes` (null when not known), `cycles`, `share`, `calls`, `inclusive` |
| `functions_shown`, `functions_all` | how many are listed, and how many ran |
| `lines` | C lines by cycles: `file`, `line`, `text`, `cycles`, `share`, `bytes`, `asm` (each instruction's `address`, `text`, `executions`, `cycles`) |
| `lines_shown`, `lines_all` | as for functions |

`size`: `build`, `image` (bytes in the output file), `segments` (each segment's `bytes` and `in_image`),
`functions` (as `report`'s, without the cycles), `functions_all`, `lines` (`file`, `line`, `text`, `bytes`),
`lines_all`.

`diff`: `a`, `b`, `same_output`; when it is false, `error` (and the exit status is 2). Otherwise `cycles_a`,
`cycles_b`, `cycles_change` (each run's total less its host waits, and under OODOS less what isn't the program's own),
`hostwait_a`, `hostwait_b`, `others_a`, `others_b` (under OODOS, interrupts, other processes and idle; else 0),
`image_a`, `image_b`, `image_change`, and `functions`: those that changed, each with
`name`, `cycles_a`, `cycles_b`, `cycles_change`, `bytes_a`, `bytes_b`, `bytes_change`; `functions_changed` counts
them.

`hot-sequences`: `run`, `by` (`text` or `mnemonics`), `total`, `sequences` (each with `instructions`, `length`,
`cycles`, `executions` of its first instruction summed over its places, `places`, `at`: up to five addresses),
`sequences_all`.

## Tests

`python3 -I util/profile/test/test_ooprof.py`: a saved run of `util/profile/test/t.c` (its profile from ooe-6502's
profiler) whose report adds up exactly, code with no symbol listed as such, `diff` refusing a different output and
leaving host waits out, and the rest. run816's self-test (ci/check-run816.sh) profiles its host I/O program: the run
unchanged by `--profile`, the same profile twice, and `report` adding up. The gate runs both for a change to
`util/profile/` (ci/test-map.txt). Under OODOS, test_ooprof.py checks a profile moved as OODOS would load it, and
test/oodos/profile.sh profiles test/oodos/prof.c on the card. It checks that the split adds up to the harness's
count of the run's cycles, and that the program loaded at two different addresses gives the same report by
function: the same own cycles, calls and bytes, and the same C lines. A function's inclusive cycles hold OODOS's
work for it, which can depend on where the program is: its end frees its memory, found in the page allocator's
table.

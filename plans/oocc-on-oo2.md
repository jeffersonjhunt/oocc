# oocc on the OO-2: can the compiler, assembler and linker run under OODOS 2.x? — study

Phase 4 of the plan for developing on the OO-2 itself (oocs `docs/plans/on-oo2-development.md`), and the first look
at BRIEF.md's stage C5 (self-hosting). A study with measurements, ending in a go or no-go for the owner. Branch
`study/oocc-on-oo2`; nothing in it changes oocc's build, libraries or tests. Done 2026-12-09, at oocc 5936b8d93 and
oodos 5cc5617.

## The answer in short

- **The assembler and the linker run on the 65816 today.** ca65 and ld65, built by oocc with small source changes
  (`util/selfhost/port.patch`), run in run816 and give the same output as the host's tools: ld65's images are
  byte-identical, and ca65's objects link to byte-identical images (they differ only in the version string, the
  time and the source files' times).
- **The compiler doesn't build yet.** 27 of cc65's 84 modules fail, on C that oocc's front end and back end don't
  take: frames over 255 bytes, structs returned by value, C99 declarations, non-constant initialisers, `long long`
  and `double`. Its size is estimated from what builds: about 390-425 KB of code.
- **Each tool fits OODOS's program format**: up to 16 segments, code in up to 15 banks, static data in one 64 KB
  bank. The compiler, at 7 or 8 code banks and 38-48 KB of static data, fits, with room but not much.
- **Memory is no problem; the C library's heap is.** A 2,000-line file needs about 2 MB of heap to compile and
  as much to assemble, against the OO-2's 15 MB. But OOCLib's OODOS `malloc` walks its 4 KB arenas one by one, and
  with 500 of them it would take longer than the compiler itself.
- **Speed: about 5 minutes for a 1,000-line program**, compiled with `-O`, assembled and linked, with a fixed
  heap (about 12 minutes with today's). Measured for ld65 and ca65 on the 65816; estimated for cc65.
- **OODOS needs nothing new to run them.** A program running another and getting its exit code (`PROC_RUN`), files
  up to 4 GB, 16 segments a program: all there. Asks that would help are below (a program's own path, a way to
  find the toolchain's folders, a temporary folder).
- **Recommendation: go, in stages.** The assembler and linker first, since they work; the compiler after the
  front-end work it needs, which is worth doing for oocc anyway. The C and assembly IDE (phase 5) waits for the
  compiler.

## How it was measured

Everything below is reproducible from `util/selfhost/` (the last section lists the files). The figures are
reported, not pinned.

- **Per-module sizes** (`modsizes.sh`): every `.c` file of `src/common`, `src/cc65`, `src/ca65` and `src/ld65`
  compiled by `cc65 -t oodos -O` (the large data model) and assembled; `od65 --dump-segsize` gives each module's
  CODE, RODATA, DATA and BSS. Each tool's modules are its own folder's and the `src/common` modules its host link
  uses.
- **Whole tools** (`port.sh`): ca65 and ld65 with `port.patch` applied, packed into code segments of up to 60 KB
  and linked by `lib/run816-large.cfg` with `oocc-large.lib`, then run in run816 (oocc's 65816 runner, ooe-6502's
  core) on real inputs. `shim/` supplies the three functions OOCLib lacks for them (`access`, `isatty`, `stat`) and a
  heap over run816's free banks (run816-large's own heap is one bank), with O(1) `malloc` and `free` by size
  classes. `run816 -c` gives the cycles; `run816-profile.patch` (scratch only, not applied) samples the PC and the
  stack.
- **Host counts**: the host tools (oocc's own, built `-O3` on arm64 Linux) under valgrind's callgrind for
  instruction counts, and with `mtrack.c` (an `LD_PRELOAD` counter) for the peak heap, the live blocks, the calls
  and the largest request.
- **65816 cycles per host instruction**, from runs of the same work on both:

  | Tool and input | Host instructions | 65816 cycles | Cycles per instruction |
  |---|---|---|---|
  | ld65, a small link (684 bytes out) | 3,849,172 | 52,501,887 | 13.6 |
  | ld65, a 3.4 KB link (`gen.py 10`) | 7,255,448 | 93,469,577 | 12.9 |
  | ca65, 142 lines | 2,339,719 | 34,548,955 | 14.8 |
  | ca65, 691 lines | 7,517,217 | 118,618,618 | 15.8 |
  | ca65, 1,621 lines | 15,994,258 | 258,911,802 | 16.2 |

  The compiler's times below use **15 cycles per host instruction** (13 to 16 measured). The runs are run816's: no
  SD card, and its mailbox file I/O costs about 1,000 cycles a request.
- **The heap under OODOS** (`heapsim.py`): the host tools' allocation traces (`mtrace.c`) replayed through a model
  of `libsrc/oodos/heap.c`, each request scaled by 0.48, the ratio of the 65816 ld65's bytes allocated to the host
  ld65's on the same link. It counts the arenas, and the steps of the walks that find a block and that free it.
- **Inputs**: `test/corpus/ref/yacc.c` (1,006 lines, a real program, 4.9 KB of code) and three of oocc's own
  sources as the compiler sees them for OODOS: `src/ld65/exports.c` (1,086 lines, 9.3 KB of code),
  `src/ld65/config.c` (2,095 lines, 18.6 KB) and `src/ca65/expr.c` (2,178 lines, 15.0 KB).

## 1. Size

| Tool | Modules that build | Code | RODATA | DATA | BSS | How |
|---|---|---|---|---|---|---|
| **ld65** | all 55 (with the patch) | 142,442 + 27,901 library = **170,343** | 19,572 | 2,121 | 19,788 | linked and run |
| **ca65** | all 73 (with the patch) | 176,675 + 27,718 library = **204,393** | 28,230 | 4,568 | 6,503 | linked and run |
| **cc65** | 57 of 84 | 112,556 measured; **about 390-425 KB** in all | about 42 KB static data in all | | | estimated |

- **The estimate for cc65** scales the 27 failing modules from the ones that build, two ways: by each module's host
  code size (65816 code is 1.33 times arm64 `-O3` over the 125 modules that build) and by its lines of code (14.5
  bytes a line, comments and blank lines left out). Checked against the two tools that do build, the first was
  within 3% (ca65 174 KB estimated, 177 measured; ld65 138 and 142), the second within 12%. cc65's largest modules
  (`codeopt`, `expr`, `codegen`) are estimated at about 50 KB each, each within a bank.
- **Its static data**: the host's 56 KB (constants, data and BSS) times 0.74, the ratio both built tools show
  (pointers shrink from 8 bytes to 4): about 42 KB, 38-48 KB allowing for the error.
- **Header functions are copied into each module**: cc65's headers have `static inline` functions, and oocc
  doesn't inline, so each module that calls one has its own copy. Unused ones aren't emitted. It is in the
  figures above.

**Why 27 cc65 modules fail** (and why ca65 and ld65 needed patching), counted over every failing module of the
three tools:

| What | Modules | Example | What it would take |
|---|---|---|---|
| A local more than 255 bytes from S | 19 | `char Buf[256];` in `cmdline.c`; cc65's own `codegen.c` | the back end's large frames (spec 6: "not yet built") |
| `sizeof (*p)` in p's own declaration | (some of the 19) | `Pool* P = xmalloc (sizeof (*P));` | **an oocc bug**, below |
| C99: declarations after statements | 13 | `error.c`, `macrotab.c`, `pragma.c` | the front end (cc65 never took C99's mixed declarations) |
| A struct initialised from a non-constant | 13 | `InsDesc InsAbs = *Ins;` | the front end |
| A struct returned by value, over 4 bytes | 5 | `ExprDesc` (34 bytes) in `initdata.c`, `symtab.c` | the front end and the back end |
| `long long` | 1 | `codeent.c` | the 64-bit type, or the one use rewritten |
| `double` | 3 | `common/fp.c`, `scanner.c`, `typeconv.c` | stage CF, or `fp.c` reduced to what oocc needs |
| C library gaps | 6 | `sys/stat.h`, `utime.h`, `getpid`, `access` | question 6 |

**The oocc bug.** `struct S* p = g (sizeof (*p));` is refused in both data models with "can't compile a local
more than 255 bytes from the stack pointer", though `sizeof` evaluates nothing: the local's stack offset isn't set
yet when its own initialiser is compiled. cc65's sources use the form often; ca65 and ld65 met it in five places.
A small fix of its own, with that line as its test.

**16-bit `int` in the tools' code.** The sources assume `unsigned` has 32 bits in places. Found so far:

- **ca65's hashes.** `span.c` and `lineinfo.c` hash by `(Num << 28) ^ (Start << 14) ^ End`, and
  `common/hashfunc.c`'s `HashInt` is Jenkins' 32-bit hash. In 16 bits almost every key falls in a few slots: ca65 on
  the 65816 took 2.15 billion cycles on 1,621 lines, growing as the square of the input, with 45% of a smaller
  run's samples in `HT_FindHash`. Done in
  `unsigned long` and folded to 16 bits (`port.patch`), it took 259 million.
- **No pointer kept in an integer**, as far as the compiler can tell: once patched, ca65's and ld65's modules
  compile without its warnings that a pointer loses its bank or is made from an integer. cc65's are still to see.
- So a port isn't done when it links: each tool's tests must pass on the 65816 (test/asm for ca65 and ld65, the
  corpus for cc65), not just the few runs here.

## 2. Fit against OODOS 2.x

What OODOS allows a program (programmer's guide, chapters 2 and 6; doc/oodos.md):

- **A `.816` has 1 to 16 segments**, each within one bank, up to 65,536 bytes; code reaches other segments by
  `JSL`. So a program's code can fill 15 banks, about 960 KB, beside one data segment.
- **Static data is one segment, the data bank**: constants, data and BSS together, at most 65,535 bytes (spec 9.3).
- **The stack** is 256 to 16,384 bytes, from bank 0's shared pool; the direct page, 256 bytes.
- **The heap** is OODOS's pages, any bank but 0-2, by `MEM_ALLOC`; one C object at most 65,529 bytes.

| Tool | Code segments | Static data (of 65,535) | Stack measured | Fits as one program |
|---|---|---|---|---|
| ld65 | 3, plus the library's | 41,481 | about 430 bytes | **yes** |
| ca65 | 4, plus the library's | 39,301 | about 490 bytes | **yes** |
| cc65 | 7 or 8, plus the library's | about 42 KB | not run; its parser recurses | **yes, by the estimate** |

- **No overlays, passes or far calls are needed.** Every call is already `JSL` and every function pointer 24 bits,
  so code can spread over as many banks as the format has. What is missing is only the layout: `cfg/oodos.cfg` has
  `CODE` to `CODE4` and `LIBCODE`/`LIBCODE2`, and ld65 doesn't spread one segment's files over banks. A tool of
  several files puts each file in a code segment by `--code-name` (as `port.sh` does, first fit by size) and needs
  a config with up to 14 code areas. Packing by the linker (oodos's ask 4, "ld65 packing code across banks") would
  make that automatic.
- **The stack** is small for ca65 and ld65 (deepest byte written, sampled in run816). cc65 recurses through its
  expression parser, about 12 functions a level, each with an `ExprDesc`; a few KB is likely, well inside 16 KB,
  but it should be measured once cc65 builds.
- **One C object at most 64 KB** limits the tools' growing arrays: a `Collection` of pointers holds at most 16,382
  items. ca65 asked for 102,400 bytes on the host (51,200 on the 65816) for an 11,000-line `.s`; ld65 for 49,048.
  So one source file of roughly 25-45 KB of code is the most ca65 and ld65 can take before such an array outgrows
  its bank. `Collection` would need a second level (an array of arrays) to go further.

## 3. Memory at run time

Heap on the 65816, from the simulated OODOS heap (arenas, so fragmentation included), against about 15 MB free:

| Work | Heap | Arenas of 4 KB | Allocations (frees) |
|---|---|---|---|
| cc65 `-O`, yacc.c, 1,006 lines | 0.6 MB | 146 | 59,828 |
| cc65 `-O`, exports.c, 1,086 lines | 1.6 MB | 394 | 122,738 |
| **cc65 `-O`, config.c, 2,095 lines** | **2.1 MB** | 518 | 169,591 (98,602) |
| ca65, config.c's 11,006-line `.s` | 2.1 MB | 503 | 203,963 (118,953) |
| ld65, yacc's program with `oodos.lib` | 1.7 MB | 414 | 123,737 (46,727) |

- **The compiler keeps the whole file's code in memory** (its code segments, an entry for every instruction) until
  it writes the `.s`, so its heap grows with the code it makes: about 110 bytes of heap per byte of code. ca65 is
  about the same per byte assembled.
- **ld65 reads every module's imports and exports from a library** before choosing modules, so linking with
  `oodos.lib` takes about 1.1 MB before the program's own objects (an empty `main` needs 2.3 MB on the host). Then
  roughly 20-50 bytes of heap per byte of output.
- **A D-Flat-sized project** (some 15,000 lines in a few dozen files, 100-150 KB of code): each file compiles in
  2-3 MB at most; the link takes about 3-9 MB. It fits in 15 MB.
- **Linking cc65 itself** (about 450 KB of output) would take about 10-24 MB by the same rule: likely more than the
  OO-2 has free. Self-hosting the compiler's link needs ld65 to keep less (fragments written out as sections are
  placed, or no line information), or more memory.

**The heap is the problem, not its size.** OOCLib's `malloc` under OODOS (`libsrc/oodos/heap.c`) takes 4 KB
arenas from OODOS and finds a block by first fit over the arenas, oldest first; `free` finds a block's arena by
walking the arenas too. With hundreds of arenas, nearly all full, every call walks most of them:

| Work | Arena steps (malloc) | Arena steps (free) | Cycles, by the model |
|---|---|---|---|
| cc65, config.c | 46.8 million | 27.3 million | about 5.6 billion (9 minutes) |
| ca65, config.s | 52.8 million | 31.4 million | about 6.3 billion (10 minutes) |
| ld65, yacc's link | 26.5 million | 10.9 million | about 2.9 billion (5 minutes) |

The model counts 90 cycles a step of malloc's arena loop, 45 a step of `ArenaOf`, 40 a free-list step and 300 a
call; a measurement on the real heap would replace it. Either way the walks cost more than the tools' own work.
Size classes, or a free list over all arenas and the arena found from the block's address (its bank and page),
make both O(1). That is a library change, not OODOS's.

## 4. Speed at 10.23 MHz

Host instructions times 15 cycles (13-16 measured, above), with an O(1) heap; then what today's heap adds.

| Work | Host instructions | Seconds at 10.23 MHz | Today's heap adds |
|---|---|---|---|
| cc65 `-O`, yacc.c (1,006 lines) | 90.3 million | **132** | 55 |
| ca65, yacc.s (3,863 lines) | 40.5 million | **59** | 98 |
| ld65, yacc's program with `oodos.lib` | 73.2 million | **107** | 287 |
| **yacc.c, compiled, assembled and linked** | | **about 300 (5 minutes)** | about 440 more |
| cc65 `-O`, exports.c (1,086 lines) | 179.4 million | 263 | 301 |
| ca65, exports.s (5,949 lines) | 69.8 million | 102 | 319 |
| cc65 `-O`, config.c (2,095 lines) | 309.9 million | 455 | 551 |
| ca65, config.s (11,006 lines) | 109.9 million | 161 | 614 |

- **A 1,000-line C file takes about 5 to 8 minutes** from source to program, depending on how much code it makes
  (yacc.c is mostly tables; exports.c is dense code). With today's heap, 12 to 23 minutes.
- **Without `-O`** the compiler does 43% less work (101.6 million instructions for exports.c against 179.4): about
  2.5 minutes for exports.c instead of 4.4, for an edit-compile-run cycle.
- **ld65's time with `oodos.lib`** is mostly reading the library's 680 KB and its symbols; a smaller library, or an
  index ld65 can read without the modules' imports, would cut it.
- **Not counted:** the SD card (reading the sources, the 680 KB library, and each tool's `.816`: cc65's about 450
  KB, read and relocated at every run), and OODOS's own file calls. Neither was measured; both add to the above.
- **Where the 65816 spends it**, by run816's samples with the fixed heap: in ld65, `fgetc`, OOCLib's
  `_OOCLIB_prepread` and `fread` together 27%, reading objects a byte at a time through a call each; in ca65, the
  string buffer and the 16- and 32-bit multiply helpers. A `getc` that reads its buffer inline would help both.

## 5. What OODOS would need

Nothing is needed before the tools can run: `PROC_RUN` runs a program and returns its exit code and how it ended
(OODOS 2.0), which is what a driver like `cl65` needs to run cc65, then ca65, then ld65; files are up to 4 GB with
`FS_SEEK`, `FS_DELETE` and `FS_RENAME`; a program has 16 segments. The asks, each optional, interfaces only growing:

1. **A program's own path, or its bundle's folder.** `argv[0]` is `""` and no call gives the path the program was
   run from. The tools find their headers, macro packages, configs and libraries beside their own program
   (`AddSubSearchPathFromBin`, from `argv[0]`). With the toolchain as a bundle (`OOCC.APP`, its `include/` and
   `lib/` inside), the path would let it find them wherever it is installed. Without it, the paths are built in
   (`SYSTEM:/...`) or given on every command line.
2. **Somewhere for settings a program inherits: an environment, or a search path.** `getenv` always gives none (there
   is no environment). The tools read `OOCC_HOME`, `OOCC_INC`, `OOCC_ASMINC`, `OOCC_LIB`, `OOCC_CFG` and `OOCC_OBJ`; a
   user would set the folders once. A small environment passed from parent to child (as the current folder is) would
   do.
3. **A folder for temporary files**, by convention (`SYSTEM:/Temp`, or a volume the user names). `cl65` writes the
   `.s` and `.o` between the passes; `tmpnam` and `tmpfile` need somewhere to put them.
4. **A longer command line, or nothing.** `PROC_ARGMAX` is 255 characters. A link of a few dozen objects passes
   it. The tools already read `@file` response files, so `cl65` can write one instead: no OODOS change needed,
   listed so it is decided.
5. **A faster program load, later.** Every compile loads a 450 KB compiler. Keeping a program loaded between runs
   (a resident tool the driver calls), or a faster SD path, would matter once the tools run.

## 6. The C library

The C functions the host tools call (cc65, ca65, ld65, cl65, ar65 and `src/common`), linked against `oodos.lib`:

| Missing | Used by | Built on |
|---|---|---|
| `stat` (size and modified time), `<sys/stat.h>` | all three, for the debug information's file entries, ca65's `.incbin` | `FS_INFO` |
| `utime`, `<utime.h>` | ar65, to keep a module's time | `FS_SETINFO` |
| `access` | `searchpath.c`, to find a file on a search path | `FS_INFO` |
| `isatty` (declared in `<unistd.h>`, not built) | `consprop.c`, for coloured messages | `PROC_STDIO`, or always 0 |
| `getpid` | `fname.c`'s temporary names | `PROC_SELF` |
| `realpath` | `searchpath.c`, the program's own folder | ask 1 |
| `fork`, `execvp`, `waitpid` | cl65 (`spawn-unix.inc`) | a `spawnvp` over `PROC_RUN` |
| `pow` | cc65's scanner, for floating-point constants | stage CF, or removed |
| `difftime` | ar65, with `stat`, to compare a module's time | trivial |

Also declared in `<unistd.h>` and not built: `read`, `write`, `lseek`, `chdir`, `getcwd`, `mkdir`, `rmdir`. The tools
don't need them. `system` is there but has no command processor (it returns 0); `getenv` always gives none.

Beyond the missing functions: **the heap** (question 3), and **`fgetc` and `fread` speed** (question 4).

## 7. Alternatives, if the full compiler doesn't come

- **The assembler and the linker alone on the OO-2.** They work now. With them, assembly programs (OODOS's own
  style for small tools) are written and built on the machine, and C compiled elsewhere can be linked there. The
  IDE could be an assembly IDE first.
- **A smaller compiler made for the machine.** A one-pass compiler in the manner of Small-C, writing ca65 source,
  with no optimiser and a subset of C, might be 40-60 KB and several times faster than cc65 without `-O` (a guess:
  nothing was built). Its
  code would be worse, and it is a second compiler to keep correct. Not recommended while cc65 itself can be made
  to fit.
- **cc65 without its optimiser on the machine**: the same compiler, built without `codeopt.c` and the optimiser's
  passes, smaller (by perhaps 50 KB) and 40% faster. Programs that need speed are rebuilt with `-O` elsewhere, or
  on the machine overnight.

## Recommendation

**Go, in stages.** The assembler and linker are close: they run, they agree with the host's, they fit. The compiler
needs front-end and back-end work that oocc should do anyway (large frames, struct returns, C99's declarations,
non-constant initialisers), and then needs measuring for real. Five minutes for a 1,000-line program is slow for an
IDE in the manner of Turbo C; with `-O` off, a smaller library and an O(1) heap, two to three minutes is a fair
expectation. The IDE (phase 5) decides after stage 3 below.

**First steps, if go:**

1. **The library and the bug** (small branches, oocc): `malloc` and `free` in O(1) under OODOS; `stat`, `access`,
   `isatty`, `getpid`, `utime` and a `spawnvp` over `PROC_RUN`; a faster `getc`; and the `sizeof (*p)` bug. Each is
   useful to every OODOS program, not only the tools.
2. **ca65 and ld65 as OODOS programs**: `port.patch`'s changes made properly in `src/` (16-bit-safe hashes, no
   frames over 255 bytes, C89 declarations), a multi-bank layout for tools of several files, and both run on the
   emulated OO-2 by test/oodos's harness: their own tests (test/asm) passing there, and the times measured with the
   SD card. Then on the card.
3. **The compiler**: the back end's large frames first (19 modules), then struct returns over 4 bytes and the C99
   forms, `fp.c` reduced to what oocc uses, `codeent.c`'s one `long long` rewritten; cc65 built as an OODOS program,
   its corpus run on the 65816, and its speed and stack measured. That measurement, not this estimate, decides
   phase 5.

The asks for OODOS (question 5) go to oodos when step 2 shows which are wanted; none blocks steps 1 to 3.

## The study's files (util/selfhost/)

Measuring aids, not part of oocc's build or tests:

- `modsizes.sh`: every module of the tools compiled for OODOS, with its segment sizes or why it failed.
- `port.sh`, `port.patch`, `shim/`: ca65 and ld65 built for run816 (the patch's changes are the least that let oocc
  compile them, and fix the 16-bit hashes); `shim/heap.c` is the size-class heap the runs used.
- `gen.py`: a C file of N similar functions, for links and assemblies of a chosen size.
- `mtrack.c`, `mtrace.c`: a host malloc counter and tracer (`LD_PRELOAD`).
- `heapsim.py`: the OODOS heap model the traces are replayed through.
- `run816-profile.patch`, `prof.py`: run816 sampling the PC and the stack's depth, and the profile by function.

# C programs for OODOS 2.x

oocc builds native 65816 C programs that OODOS 2.x runs: `.816` files, put on an OOFS volume and run from the
shell or by another program (`PROC_RUN`).

## Building

```
cl65 -t oodos -O -o HELLO.816 hello.c
```

`-t oodos` does the whole job:

- it compiles native 65816 code in the LARGE model (`--model large`, defining `__OODOS__`);
- it takes its headers from the native C library (`include/`);
- it links with `lib/oodos.lib` by `cfg/oodos.cfg`;
- ld65 writes the `.816` itself.

Without `-o`, the program is named after the first source file, with `.816`. An object compiled for MEDIUM doesn't
link.

Every OODOS call is available through `<oodos.h>`, for what C's library doesn't do: `oodos_call(fn, arg)` and
`oodos_callp(fn, pointer)` return 0 or OODOS's error, leaving A and X in `oodos_a` and `oodos_x`.

**`<oodos.h>` beside oodos's `os.h`.** A program may include both, in either order. Each macro they share (the
function numbers, the errors, the flags) is spelled in `<oodos.h>` exactly as `os.h` spells
it, `0x0001u` and so on, so the second definition is identical to the first and not an error. The values are
`unsigned int`, as `os.h`'s are. oocc's own names (`oodos_call`, `oodos_callp`, `oodos_a`, `oodos_x`,
`struct oodos_*`) are not in `os.h`. `test/oodos/osh.sh` checks this against the pinned oodos's `os.h`
(`util/run816/oodos.pin`): every macro `<oodos.h>` defines is there, spelled the same, but for the few names
`<oodos.h>` has ahead of the pin (osh.sh's `PENDING`), which are checked once the pin has them.

## What a program links

A program carries only what it uses ([plans/lean-start.md](https://github.com/jeffersonjhunt/oocc/blob/7d6b536d21499b7aa7a32212ed7e109443cd38d5/plans/lean-start.md)). `int main(void) { return 0; }` is well under 1 KB: crt0,
`exit()` and the runtime's call helper. Three things come in only when a program asks for them:

- **argv.** The command-line parser is linked only when `main` takes parameters (`main(int argc, char** argv)`):
  the compiler asks for it then, and not for `main(void)`.
- **stdio.** The streams, their buffers and `fclose` come in with the first function that writes or opens a stream
  (`printf`, `puts`, `fopen` ...). A program that only reads `stdin`, or never touches a stream, doesn't link the
  flush at exit.
- **The rest of the library by what it calls.** The `<ctype.h>` table, the locale, the `strerror` messages and the
  time names are modules of their own: `isdigit` doesn't bring the stream buffers, nor `printf` the messages.

A program that calls OODOS only through `<oodos.h>` (`oodos_call`), and uses `string.h`'s functions, links little
beyond them.

## How much code

A function's code must fit in one bank, up to 64 KB, since the 65816's program counter wraps within its bank. A file's
code may span banks: the compiler fills a code segment with the file's functions up to 60 KB, then goes on in the
next (`CODE`, `CODE2`, `CODE3`, and on to `CODE14`). Each is a `.816` segment of its own, which OODOS loads into a bank of its
choosing. A function larger than 60 KB is a compile-time error naming it. `cl65 --code-bank-limit N` changes the
60 KB (0 turns the split off). The library's code is in `LIBCODE`, a segment of its own (`LIBCODE2` is there for a
library file larger than the limit).

`oodos.cfg` gives `CODE` to `CODE14`, which with `LIBCODE` and `DATA` are the 16 segments a `.816` may have, so a
single-file program has up to 14 times the limit of its own code, in at most 14 segments, plus the library's; ld65
refuses a `.816` of more than 16 segments, so a program that also has `LIBCODE2`, or Objective-C's records (the
memory area `OBJC`), has one fewer for each. `CODE5` to `CODE14`
come after `LIBCODE2` in the file, so a program that doesn't use them links as it did before they were there. A
program of several files is different. Each file's code starts in `CODE`, and ld65 doesn't split a segment, so the
files' `CODE` together must fit in one bank, beside crt0's few hundred bytes. Past that, place files apart with
`--code-name CODE2` (and so on, to `CODE14`), each such segment up to a bank. A `.816` has at most 16 segments.

## The stack

```
cl65 -t oodos --stack-size 1024 -o HELLO.816 hello.c      (or ld65 -D __STACKSIZE__=1024)
```

The stack can be 256 to 16,384 bytes, and is 4,096 if not given. Anything outside that range is refused at the link.

**A stack is shared memory.** OODOS gives every running program its stack, its direct page and its command line from
bank 0's one pool. A program that runs another holds its own stack while the other runs, and so on down the chain.
Don't ask for 16 KB just to be safe. Measure what the program uses, and ask for that with some room above it.
oocc's OODOS harness (`test/oodos/run.sh`, `suites.sh`) reports each run's deepest stack use. A C program that doesn't
recurse deeply or keep big arrays in its locals uses a few hundred bytes. The first test program's deepest run used
292 bytes, OODOS's own calls included. Over cc65's test/corpus/val and test/corpus/ref (343 programs), the median
was about 110 bytes and the deepest 281 to 444, depending on the batching and where interrupts land.

## The command line

`main(int argc, char** argv)` gets `argc` and `argv` from the command line OODOS passes (`main(void)` links none of
this):

- `argv[0]` is the program's file as a full path, `NAME:/a/b/PROG.816` (a bundle's `COMMAND.816`), however it was
  run: a bare name the shell found, a relative path or a full one. OODOS 2.14 gives it (`PROC_PATH`); on an older
  OODOS `argv[0]` is `""`. A program's own files are in its `argv[0]`'s folder.
- Spaces separate words.
- Double quotes keep spaces inside a word, and are removed: `a "b c" d"e f"g ""` gives `a`, `b c`, `de fg` and
  an empty word.
- Nothing escapes: there is no way to put a double quote in a word.

## Files, the console and the rest

- **Files.** C's files are OODOS's (`FS_OPEN` and the rest), with paths as OODOS takes them (`NAME:/path`, or
  relative to the current folder). fopen's `x` (`"wx"`) is refused if the file exists. A `"+"` stream's first
  operation may be a read or a write (from oocc 1.13, oocc#203: it was refused until an `fseek`), and on an append
  stream (`"a"`, `"a+"`), after a write, `ftell` and `fgetpos` count from the file's end, where each write goes.
  Output may follow input on a `"+"` stream without an `fseek` when the input met the end of the file. `rename` to
  another volume fails with `EXDEV`. OODOS's errors appear as errno's (`ENOENT`, `EEXIST`, `ENOTDIR`, `EISDIR`,
  `ENOTEMPTY`, `ENOSPC`, `EROFS`, `ENOMEM`, `EINVAL`, `EBUSY`, `EMFILE`; anything else `EIO`), and `strerror` gives
  their words.
  A stream on a file is fully buffered, with 2 KB from the heap: what is written reaches the file when the buffer
  fills, and at `fflush`, `fseek`, `fclose` and the program's end (it was a line at a time before). A
  program ended by Break, or by a fault, loses what is still in its buffers; `setvbuf` changes a stream's buffering.
  **A large `fread` or `fwrite` moves by DMA** (from oocc 1.13, oocc#177): a request at least as large as the
  stream's buffer (2 KB, or what `setvbuf` gave) takes what the buffer holds, then goes straight to `FS_READ` or
  `FS_WRITE` on your memory, which OODOS fills or empties by DMA, as `read` and `write` do: the CPU doesn't copy it.
  Smaller requests go through the buffer, but one whose bytes cross a bank goes straight too, and is split where
  your buffer crosses it (OODOS refuses a buffer that does), so a block from `MEM_ALLOC` with `MAF_CROSS` may be
  read into or written from whole, or a record at a time. The console's streams (`stdin`, `stdout`, `stderr`) are
  as they were, through the buffer: a request on them needs a buffer within one bank. A call moves at most 65,535
  bytes (`size_t`); a larger block is read in several. `ftell`, `fseek`, `ungetc`, the end-of-file and error
  indicators and update streams work as they do for a small request.
- **POSIX's file calls** (`<fcntl.h>`, `<unistd.h>`; from oocc 1.13): `open`, `read`, `write`, `lseek`, `close`,
  `unlink`, `mkdir` and `rmdir`, and `<stdio.h>`'s `remove` and `fileno`, over OODOS's file calls, so a program
  ported from a POSIX system needs no file layer of its own.
  - **One set of descriptors**, stdio's: 0, 1 and 2 are the console, stdin, stdout and stderr, and a file's
    descriptor is its OODOS handle plus 2 (3 to 34), whether `open` or `fopen` opened it. `fileno(stdout)` is 1,
    and `read(fileno(fp), ...)` reads `fp`'s file (past what `fp`'s buffer holds). `read(0, ...)` reads the console
    as `stdin` does, a line at a time from the same line; `write(1, ...)` and `write(2, ...)` go where `stdout`
    and `stderr` go. `stdout` is line-buffered: `printf` with a newline, then `write(1, ...)`, come out in that
    order; a line not ended comes out after `write`'s bytes unless `fflush(stdout)` comes first. `close` of 0 to 2
    does nothing and gives 0.
  - **Output redirected to a file that takes no more** (its volume full, its card gone; from oocc 1.14, oocc#200):
    `write(1, ...)` and `write(2, ...)` give the bytes OODOS took, fewer than asked, or -1 when it took none, with
    `errno` OODOS's error as the table below maps it (`ENOSPC` for a full volume, `EROFS` write-protected, and so
    on; `EIO` when OODOS gives none); `printf` then gives a negative count, `fputs` and `fflush` `EOF`, and `ferror`
    is set. What was taken isn't written again: OODOS takes nothing more on a handle whose write has failed. OODOS's
    count is of bytes taken into its buffer for the file (the OODOS 2.x Programmer's Guide, chapter 2): those may
    still fail to reach it, which OODOS tells when the file is closed. A 0 byte goes by `CON_OUT`, whose failure
    OODOS never reports, so it is always counted as written. (To oocc 1.13, every byte was said to be written.)
  - **`open`**: `O_RDONLY`, `O_WRONLY` or `O_RDWR`; `O_CREAT`, and `O_EXCL` with it (`EEXIST` if the file is
    there); `O_TRUNC` and `O_APPEND` (each write at the end, wherever `lseek` put the position), with write access,
    and left out without it. The mode argument is taken and not used: OODOS has no permissions. A folder opens
    read-only, and `read` on it is `EISDIR`.
  - **`lseek`**: `SEEK_SET`, `SEEK_CUR` and `SEEK_END`, the new position. Past the end is allowed: `read` there
    gives 0, and `write` there leaves a gap of zeros. The console's descriptors are `ESPIPE`.
  - **`read` and `write`** move up to 65,535 bytes a call, and give an `ssize_t` (`<sys/types.h>`, `<unistd.h>`): 32
    bits, signed, so every count comes back as itself, past 32,767 too, and an error is -1 in all 32 bits (from
    oocc 1.13; 1.12's `int` gave a count past 32,767 as a negative number). Keep the result in an `ssize_t` or a
    `long`: an `int` is 16 bits, and cuts a count past 32,767 back to a negative one. At the end of a file `read`
    gives what is left, then 0. `write` writes them all, or fails. `<limits.h>`'s `SSIZE_MAX` is the type's limit,
    2,147,483,647; a call still moves at most 65,535 bytes.
  - **`unlink`** deletes a file, or an empty folder (as `remove` does, which calls it); **`rmdir`** only a folder
    (a file is `ENOTDIR`). `mkdir`'s mode argument is not used either.
  - **Linking**: each call is a module of its own, so a program links only the calls it makes (the console's code
    comes with `read` and `write`), and a program with its own of any (`close`, say) still links.
  - **`errno`**: OODOS's error, by this table (`libsrc/oodos/oserr.c`), for these calls and stdio's. On a
    descriptor, a handle not open, or not open for that (a write on `O_RDONLY`), is `EBADF`.

    | OODOS | errno | | OODOS | errno |
    |---|---|---|---|---|
    | `E_NOTFOUND` | `ENOENT` (`EBADF` on a descriptor) | | `E_NOSPACE` | `ENOSPC` |
    | `E_EXISTS` | `EEXIST` | | `E_WPROT` | `EROFS` |
    | `E_NOTDIR` | `ENOTDIR` | | `E_NOMEM` | `ENOMEM` |
    | `E_ISDIR` | `EISDIR` | | `E_BADNAME`, `E_BADARG` | `EINVAL` (`EBADF` on `read`'s and `write`'s descriptor) |
    | `E_NOTEMPTY` | `ENOTEMPTY` | | `E_BUSY` | `EBUSY` (deleting a file that is open) |
    | `E_FULL` | `EMFILE` (32 handles open) | | anything else | `EIO` |

    And the library's own: `EBADF` for a negative descriptor, `read` of 1 or 2 and `write` of 0; `EINVAL` for
    `open` with no access bits, `lseek` with an unknown whence or to before 0; `ESPIPE`, `lseek` on the console.
  - Not built: `creat` and `syncfs`, which `<fcntl.h>` and `<unistd.h>` declare all the same, and `fdopen` (not
    declared).
- **The console.** `stdin`, `stdout` and `stderr` are the console. `\n` goes out as CR LF. Input comes a line at a
  time, echoed: Backspace takes a character back, Return ends the line as `\n`, and Ctrl-D at a line's start is the
  end of the file. So is ^Z ($1A), anywhere in a line: what was typed before it is read first, then the end of the
  file. From OODOS 2.3, a program whose input is redirected from a file gets ^Z past its end. `clearerr(stdin)` reads
  on.
- **Time.** `time()` is the real-time clock's local time, counted as if it were UTC. `clock()` counts milliseconds
  since the program started (`CLOCKS_PER_SEC` is 1000).
- **Ending.** `exit()` and main's return run the `atexit` functions, flush and close the streams (if any was
  opened or written: output still in a buffer is written, a file left open is closed with its data), and end the
  program with the status as its exit code.
- **abort() and signals** (`<signal.h>`; oocc#196). `abort()` raises `SIGABRT`. With no handler, it writes
  "Abnormal termination (SIGABRT)" to stderr and ends the program by `OS_EXIT` with exit code 1 (`EXIT_FAILURE`),
  as `_Exit` does: the streams are flushed and closed, the `atexit` functions are not run. It is an ordinary end, not
  a fault: the parent sees code 1, not `E_FAULT`. A handler set by `signal()` is reset to `SIG_DFL` before it is
  called. If it returns from `abort()`'s signal, the program still ends with code 1; from `raise()`, `raise()`
  returns 0. A handler may also leave by `longjmp()` to a `setjmp()` in the program, from `abort()` or `raise()`, and
  the program goes on from there. Only `raise()` sends a signal: OODOS has none of its own, and `SIGFPE`, `SIGILL`,
  `SIGINT`, `SIGSEGV` and `SIGTERM` are ignored unless a handler is set. (Issue 196's fault, a program that left
  a SIGABRT handler by `longjmp()` and then ended by BRK, wasn't abort's: it was the Objective-C runtime's cache
  write past its end, R184-1, fixed in oocc 1.13.)
- **Folders, files' details and other programs** (`<unistd.h>`, `<sys/stat.h>`, `<utime.h>`, `<process.h>`):
  - `getcwd` and `chdir` are OODOS's current folder (`PROC_CWD`, `FS_CHDIR`); `getcwd` gives the whole path,
    `NAME:/path`, and `ERANGE` when the buffer is too small.
  - `stat` (`FS_INFO`) gives `st_mode` (`S_ISDIR`, `S_ISREG`; `S_IRUSR` always, `S_IWUSR` unless the file is
    locked, `S_IXUSR` for a folder, a `.816` name or a program's type), `st_size`, `st_ino` (OODOS's id) and the
    three times; `st_dev`, `st_nlink`, `st_uid` and `st_gid` are 0, 1, 0 and 0. `utime` (`FS_SETINFO`) sets the
    modified and accessed times, `NULL` for now; OODOS keeps them to 2 seconds, 1980 to 2107 (`EINVAL` outside it).
  - `access` is `stat`'s answer: `W_OK` fails with `EACCES` on a locked file and `EROFS` on a read-only volume,
    `X_OK` with `EACCES` where `stat` gives no `S_IXUSR`.
  - `realpath` resolves `.`, `..` and doubled slashes against the current folder into `NAME:/path`, and fails if
    the result isn't there (`ENOENT`); a null buffer gets one from `malloc`.
  - `isatty` is 1 for the console and 0 (`ENOTTY`) for a file; on an OODOS before 2.3, which can't say
    (`PROC_STDIO`), every descriptor counts as the console. `getpid` is the program's process number.
  - `spawnv (P_WAIT, path, argv)` and `spawnvp` run another program and wait for it (`PROC_RUN`), giving its exit
    code. Its command line is `argv[1]` on, each word with a space in it (or empty) in double quotes, at most 255
    characters (`E2BIG`); a word with a double quote in it can't be passed (`EINVAL`), as OODOS's command line has
    no way to hold one. A program that faults gives `-1` with `EFAULT`, one stopped by Break `EINTR`, one OODOS
    can't load `ENOEXEC`. Only `P_WAIT`: OODOS runs one program at a time.
  - `spawnvp` runs a name with `:` or `/` as the path it is, and looks for any other in `PATH` (`getenv`) alone, as
    OODOS's shell does from OODOS 2.15: its entries in order, split at `;`, the spaces at either end of each dropped
    and an empty one passed over. An entry names a folder, read from the current folder at the time of the search
    when it is relative (`BIN`, `../BIN`, `/BIN`, `TOOLS:BIN`); `.` is the current folder. In each entry the name is
    tried as it is, then with `.816`, then with `.APP`, and the first that is a program runs; a folder that isn't
    there, or a file, finds nothing. A path built may be 511 characters: an entry too long for it is passed over
    whole, never cut short. No folder is built in, and `PATH`'s order alone decides: there is no "commands first"
    rule (the shell dropped it too). With `PATH` unset or empty, a name without `:` or `/` is `ENOENT`: only paths
    run. So it is on an OODOS before 2.14, which has no environment.
  - Not here: `difftime` and `pow`, which need `double`, which oocc doesn't have yet.
- **The environment** (`<stdlib.h>`, OODOS 2.14): each program has its own variables, a copy of its caller's made
  when it was loaded; the shell's `SET` sets the shell's. `getenv` finds a name without case, as OODOS compares
  names. It reads the whole environment once (`PROC_ENVLIST`) into a copy on the heap of its exact size, at most
  4,097 bytes (`ENV_MAX` and a 0), and gives pointers into it, which stay valid and keep their values through later
  `getenv` calls, until the program sets or removes a variable. `setenv` and `unsetenv` (POSIX's, `PROC_ENVSET`)
  change only the program's own variables, which the programs it runs then get a copy of; never its caller's.
  `EINVAL` for a name that is empty, has an `=`, or isn't letters, digits and `_` (not starting with a digit, at
  most 31), or a value over 511 characters; `ENOMEM` past `ENV_MAX`. On an OODOS before 2.14, `getenv` finds
  nothing and `setenv` fails with `ENOSYS`.
- **The heap.** `malloc` takes memory from OODOS as the program needs it, 4 KB at a time, or less in the data bank
  when 4 KB isn't free there (16, 8, 4, 2 or 1 pages, as long as that holds the block asked for). A block bigger than
  4 KB gets memory of its own, up to a bank: at most 65,529 bytes. Outside the data bank the runs it asks OODOS for
  grow, 4 KB, then 8, 16, 32 and 64 KB, cut into 4 KB arenas as they're needed, so a program with a large heap holds
  a few of OODOS's 512 memory runs, not hundreds. Free blocks are kept in lists by size, so `malloc` and `free` take
  about the same time however large the heap. Everything is freed when the program ends.

## Threads

From 1.15, on OODOS 2.17 or later, a program may run threads by C11's `<threads.h>` (oocc issue 254): every call is
built over OODOS's threads calls, the library's shared state is locked once a second thread has started, and
`errno` and `oodos_a`/`oodos_x` are each thread's. [doc/guide/threads.md](guide/threads.md) says what each call does
and what is still one thread at a time. An object built before 1.15 that reads `oodos_a` or `oodos_x` may be called
from the main thread only. `test/oodos/threads.sh` runs the threads tests, on OODOS 2.17's beta card
(`test/oodos/threads-card.pin`).

## The OO-AP

The OO-AP is the OO-2's math card: floating-point arithmetic, conversions, the transcendentals, and numbers as text.
`<ooap.h>` gives a C program the card's scalar operations through OODOS's group `$15` (OODOS 2.14; the OODOS 2.x
Programmer's Guide, chapter 7, "The OO-AP"). It is in `oodos.lib`, so a program that doesn't use the card doesn't
link it, and it needs no `float` from the compiler.

```
#include <stdio.h>
#include <ooap.h>

int main(void)
{
    char t[32];

    ooap_require();                                     /* or "OO-AP required", and exit(1) */
    ooap_ftoa(ooap_div(0x40490FDBul, 0x40000000ul), t); /* pi / 2, as text */
    puts(t);
    return 0;
}
```

- **Taking the card.** One program holds the card at a time. `ooap_open()` takes it in C's mode: nearest-even
  rounding, every result rounded to 24 bits. It returns 0, or OODOS's error: `E_NODEV` with no card (or one OODOS
  doesn't drive), `E_BUSY` when another program holds it, `E_IO` for a card that failed OODOS's check, `E_NOFUNC` on
  an OODOS without the group. `ooap_require()` is the same for a program that can't go on without the card: it
  writes "OO-AP in use" (for `E_BUSY`) or "OO-AP required" (any other failure) to stderr and exits with 1.
  `ooap_close()` gives the card back. A program that ends holding it gives it back however it ends, and OODOS
  clears its registers, so no number passes to the next program.
- **Values** are `uint32_t`, a number's bits: IEEE single, a `float`'s bits, unless `ooap_format()` chose MBF32
  (GW-BASIC's single), INT32 or FIXED (16.16). The card keeps IEEE single as a storage format, not IEEE arithmetic:
  it has no infinities, NaNs or denormals. An infinity loads as the largest value and a NaN as 0 (OPERR); a result
  past the range saturates (OVF), and one below it flushes to 0 (UNF).
- **The operations:** `ooap_add`, `ooap_sub`, `ooap_mul`, `ooap_div`, `ooap_cmp` (-1, 0 or 1), `ooap_sqrt`,
  `ooap_floor` and `ooap_trunc`; `ooap_sin`, `ooap_cos`, `ooap_tan`, `ooap_atan`, `ooap_atan2` (and the magnitude),
  `ooap_exp` and `ooap_log`, within 1 ulp (tan within 2 where |cos x| < 2^-8); `ooap_convert` between any two of
  the card's formats (MBF40, IEEE32, INT8, INT16, INT32, FIXED, MBF32 and MBF64), with `ooap_fromlong` and
  `ooap_tolong`; and `ooap_ftoa` and `ooap_atof`, a number as text and back, as GW-BASIC's `STR$` and `VAL` write
  and read a single.
- **Errors.** After each operation `ooap_errcode` holds the card's ERRCODE bits (`OOAP_EC_OVF`, `_UNF`, `_DZ`,
  `_OPERR` ...): the command's, ORed with those of the store of its result, as ooap's test vectors give them. So
  for an operation of two operands the first's load isn't in it: an IEEE infinity or NaN as the first operand loads
  as the largest value or 0 without OPERR, while as the second it sets OPERR. A divide by 0 sets DZ and gives the
  largest value of the dividend's sign.
- **The card's names** (`OOAP_FMT_*`, `OOAP_EC_*`, `OOAP_C_*` and the registers' offsets) are ooap's own header's,
  which `<ooap.h>` includes: `include/ooap/`, vendored by ooap's `make_vendor.py` from ooap at `util/run816/ooap.pin`.
- **Speed.** The library drives the card's registers itself, with no system call per operation; the arithmetic and
  the transcendentals are in assembly (`libsrc/oodos/ooapop.s`). On the emulated card an add, a multiply or a divide
  takes about 340 cycles a call, the call included; GW-BASIC's own single-precision add, multiply and divide take
  about 370, 1,700 and 3,300 on the CPU. A program that uses the card links about 2 KB of the library.

### The OO-AP's jobs and direct mode

From OODOS 2.18 (group `$15`'s interface 2; the Programmer's Guide, chapter 7, "The OO-AP's jobs and direct mode")
the program holding the card also has its **jobs**, an operation over many elements of the card's 1 MB of vector
memory sent through the card's command ring, and its **direct mode**, sixteen 64-byte vector registers, V0-V15, that
the program drives itself with no system call. `<ooap.h>` wraps each call. Each takes the card's lock, as the scalar
calls do, and returns 0 or OODOS's error (`<oodos.h>`'s `E_` codes, `E_NOJOB` among them; `E_NOFUNC` on an OODOS
before 2.18). The card's own records and statuses (the JOB record, PROG_DEF's arguments, `OOAP_E_*`) are its host
contract's, as `<ooap/ooap.h>` names them.

```
#include <ooap.h>

static unsigned long a[16], b[16], sum[16];

int main(void)
{
    struct ooap_ask q = {0};

    ooap_require();
    ooap_direct(0);                                     /* the direct registers, until ooap_close() */
    q.vl = 16;                                          /* 16 lanes */
    q.vin = 1; q.in = b; q.inlen = 64;                  /* V1 = b, through DIN */
    ooap_ask(&q);
    q.vin = 0; q.in = a;                                /* V0 = a; then V2 = V0 + V1, 32-bit lanes */
    q.op[OOAP_DOP_OP] = 0x10;                           /* VADD */
    q.op[OOAP_DOP_MODE] = OOAP_DM_W32;
    q.op[OOAP_DOP_REGS] = 0x20;                         /* V2 (high nibble) = V0 (low) ... */
    q.op[OOAP_DOP_SRC2] = 0x01;                         /* ... + V1 */
    q.vout = 2; q.out = sum; q.outlen = 64;             /* the answer, through DWIN */
    return ooap_ask(&q) || q.err;                       /* q.err: the card's DERR, 0 or why */
}
```

- **Vector memory.** `ooap_alloc(bytes, &handle)` gives a handle (1-255, the card's own number, as a job's record
  names it), zeroed; `ooap_free(handle)` frees it. `ooap_write` and `ooap_read` move bytes between the program's
  memory and a handle, by DMA; `ooap_fload(handle, offset, fd, &length)` moves an open file's bytes straight into
  one (`fd` an `open()` descriptor, or a stream's `fileno()` before the stream has read).
- **Overlays.** `ooap_ucload(mc, length, &why)` loads a `.MC` overlay from memory (`mc` 0 empties the bank), and
  `ooap_ucfload(fd, length, &why)` from an open file, which may be in the program's own bundle
  (`NAME.APP/OVERLAY.MC`). A refused overlay's status and reason are in `why`'s low and high bytes.
- **Jobs.** `ooap_job(rec, flags, &result)` sends one 44-byte JOB record and waits (`OOAP_WAIT`), or comes back once
  it is sent (`OOAP_NOWAIT`), to be asked with `OOAP_POLL` (`rec` 0) until `result.running` is 0. `ooap_batch(recs,
  n, &in, &out, flags, &result)` sends up to 16 in order, with a write before them and a read after (either 0 for
  none). The results are the card's: the status (0, an exception or a refusal, which is not an error), the elements
  done, the first exception's element, and a batch's record they are from. A poll with nothing sent is `E_NOJOB`.
- **Direct-mode programs.** `ooap_prog(def, length, &status)` defines one from PROG_DEF's arguments (its number,
  input and output registers and flags, then its steps); `ooap_progfree(n)` frees one, or all with 0.
- **The direct registers.** `ooap_direct(&regs)` gives them to the program until `ooap_close()` (and `regs` their
  address, for code of the program's own). `ooap_ask(&q)` asks one question: VL set if `q.vl` isn't 0; `q.inlen`
  bytes written through DIN into register `q.vin` from its byte 0; then the program `q.prog` run (DRUN), or the DOP
  instruction `q.op` issued, or neither (`q.op[0]` 0: an AUTO program that DIN's writes start); DSTAT read until
  BUSY clears; then `q.outlen` bytes of register `q.vout` read through the window DWIN. The card's answer is in
  `q.stat`, `q.err`, `q.elem` and `q.step` (DSTAT, DERR, DELEM and DPSTEP). It is `E_NOTFOUND` before
  `ooap_direct()`, and `E_BADARG` for more than 64 bytes or a register or program out of range.
- **Threads.** The direct registers are one set, and the card can't tell two threads apart, so a question (its DIN
  writes, its run, and the reads of its answer) is one thread's, with nothing of another's between. `ooap_ask` is
  one question under the card's lock. Code of the program's own that drives the registers takes the same lock,
  `ooap_lock()` and `ooap_unlock()` (recursive, so the library's calls may be made inside it), around each
  question, or keeps the registers to one thread.

**The direct path by hand.** A question costs a few microseconds, nearly all of it the CPU's own stores, so a
program may drive the registers itself. These lines (`test/oodos/apdir.s`, which the test runs) write V0 through
DIN, then issue V2 = V0 + V1 on 32-bit lanes, and wait. Copy them with the card's registers' address (from
`ooap_direct`) in a variable of the program's own, `regs`, 24 bits in 4 bytes; the accumulator and the index
registers 16 bits wide; and the `ooap/ooap.inc` names (`OOAP = 0` before it is included). The address is put in `r0`
in the direct page after the lock is taken, not before: once a thread exists, `ooap_lock` and `ooap_unlock` may
change A, X, Y and the direct page's scratch, `r0`-`r3` and `rq`, as any call may (spec/abi-65816.md). The order and the width matter: a 16-bit store to the card writes its two
bytes, the lower first; DWPTR's low byte is the byte in the register and its high byte the register; each DIN store
writes the next two bytes; and DOP's last byte, `+3`, issues the instruction, so it is written last.

```
        jsl     f:_ooap_lock            ; under threads, first: it may change A, X, Y, r0-r3 and rq
        lda     regs                    ; then r0 = the card's registers, 24 bits
        sta     r0
        lda     regs + 2
        sta     r0 + 2
        lda     #$0000                  ; DWPTR: V0 (high byte), its byte 0 (low)
        ldy     #OOAP_DWPTR
        sta     [r0],y                  ; one 16-bit store: both bytes
        ldx     #0
        ldy     #OOAP_DIN
@word:  lda     operands,x
        sta     [r0],y                  ; DIN: the next two bytes, one 16-bit store
        inx
        inx
        cpx     #64
        bne     @word
        lda     #(OOAP_DM_W32 << 8) | $10       ; DOP +0 VADD, +1 32-bit lanes
        ldy     #OOAP_DOP
        sta     [r0],y
        lda     #($01 << 8) | $20               ; +2 V2 = V0, +3 + V1: the high byte, written last, issues it
        ldy     #OOAP_DOP + 2
        sta     [r0],y
        sep     #$20
        .a8
        ldy     #OOAP_DSTAT
@busy:  lda     [r0],y                  ; until BUSY (bit 7) clears
        bmi     @busy
        ldy     #OOAP_DERR
        lda     [r0],y                  ; 0, or the card's status
        sta     derr                    ; kept in memory: the unlock may change A and r0-r3
        rep     #$20
        .a16
        jsl     f:_ooap_unlock          ; under threads, once the answer is read
```

A program with no threads may leave out the two calls: the lock is taken only once a second thread has existed.
With them, read the answer through DWIN before `ooap_unlock`, and keep in memory, not in a register or `r0`-`r3`,
anything needed after a call.

`test/oodos/ooap.sh` runs on a card of its own, `test/oodos/ooap-card.pin` (`ci/fetch-card.sh --pin`), an OODOS
2.18 card with group `$15`'s interface 2. It holds the pin and the vendored headers to ooap with ooap's
`tools/check_pin.py`, then runs
`APVEC.816` (`test/oodos/apvec.c`) on the emulated OO-2. With the card fitted (`oodosrun -a`), ooap's test vectors
at the pin for C's mode (the sets `basic`, `edge` and `card`) run through the library, and every record must match bit
for bit. With the card held by another program, a program that needs it must say "OO-AP in use"; with no card,
"OO-AP required". And `APDIR.816` (`test/oodos/apdir.c`, with `apdir.s`) asks the direct registers questions whose
answers must be right, asks one from a second thread while the main thread holds the lock halfway through its own,
and makes each of the ring's calls once.

## Sixel images

From OODOS 2.14 the main screen's terminals draw a sixel image a program prints (the OODOS 2.x Programmer's Guide,
chapter 3, "Sixel images"): one screen pixel for each of the image's, its colours at 4 bits each. `<sixel.h>` writes
the string from an image a program holds. It is in `oodos.lib`, so a program that doesn't use it doesn't link it,
and it needs no floating point.

```
#include <stdio.h>
#include <sixel.h>

static const unsigned char pal[] = { 0, 0, 0,  255, 255, 255,  255, 0, 0 };   /* black, white, red */
static unsigned char px[48 * 24];

int main(void)
{
    unsigned i;

    for (i = 0; i < sizeof px; ++i)
        px[i] = (unsigned char) ((i % 48 / 8 + i / 48 / 8) % 3);
    return sixel_write(stdout, px, 48, 24, pal, 3) ? 1 : 0;     /* drawn at the cursor */
}
```

- **The image** is indexed: a byte a pixel, row by row, each an index into a palette of up to 256 colours, three
  bytes each, red, green and blue (0 to 255). `sixel_write(f, pixels, width, height, palette, ncolors)` writes an
  image held in one piece, at most a bank (65,535 bytes), to any stream: `stdout` draws it on the screen, a file
  keeps it. It returns 0, or -1 with `errno`: `EINVAL` for a size, a palette or a piece outside the limits, or the
  stream's error.
- **In pieces.** An image larger than a bank, which no C object can hold, goes in pieces of rows:
  `sixel_begin(&s, f, width, height, palette, ncolors)` (a `struct sixel` of the caller's), then `sixel_rows(&s,
  pixels, nrows)` for each piece, then `sixel_end(&s)`. Each piece lies within a bank and is a whole number of bands,
  a multiple of 6 rows, but the last. The pieces need not be in the same bank, nor kept after their call.
- **The string** is `ESC P 0 ; 1 q`, the raster attributes (the image's size), the palette as colour registers (`#n ;
  2 ; r ; g ; b`, each colour in percent, to the nearest), then the image in bands of six rows: each colour in a
  band as one run from its first column to its last, a repeated sixel as `!` and a count, then `ESC \`. Every pixel
  is set, so the image shows the same over any background, and any standard decoder (libsixel's `sixel2png`, a
  terminal that draws sixels) reads it. Percents carry 101 levels a channel, so a colour comes back from a decoder
  to within half a percent; OODOS's screen keeps 4 bits of it.
- **Speed.** The encoder looks at each pixel once to find the band's colours, then once for each colour in its band
  between that colour's first and last column, so an image of few colours a band goes fastest. Its output goes
  through a buffer of its own, so the console takes it in a few writes, not one a byte.
- **The quantizer**, for a program with RGB pixels and no palette: `sixel_quant_start(q)`, then
  `sixel_quant_add444` (RGB444 words, `$0RGB`) or `sixel_quant_add888` (3 bytes a pixel) for every piece of the
  image, then `sixel_quant_palette(q, palette, maxcolors)` makes up to `maxcolors` colours by median cut, then
  `sixel_quant_map444` or `sixel_quant_map888` gives every piece's indices. Colours are kept to 4 bits each, what the
  OO-2's screen shows, so an image of at most `maxcolors` different 4-bit colours keeps every one. Its
  `struct sixel_quant` is about 24 KB: take it from `malloc`, or make it static, not a local.

`test/oodos/sixel.sh` runs `SIXEL.816` (`test/oodos/sixel.c`) on the emulated OO-2, on a card of its own,
`test/oodos/sixel-card.pin`, an OODOS 2.14 beta card (`card.pin` has since moved to OODOS 2.17; sixel.sh still names
its own). It writes
six images (256 colours, one pixel, a band and a row, an image larger than a bank in pieces, and the quantizer's from
RGB444 and RGB888) to files, which `/usr/bin/sixel2png` decodes on the host: every pixel must be its colour
(`test/oodos/sixcheck.py`). Then it prints the first on the main screen's terminal (`oodosrun -t`), and the screen's
layer 1, read from the video card (`oodosrun -L`), must have every pixel of it as OODOS takes its colours.

## The freestanding library, for an image with no crt0

OODOS's own C that the kernel enters (`OOFS.BIN`) has no program start: no crt0, no system layer, no heap. It
links `lib/oocc-free-large.lib` (spec/abi-65816.md 9.7, "The freestanding library"), which holds:

- `string.h`'s functions that need nothing else: `memchr`, `memcmp`, `memcpy`, `memmove`, `memset`, `strcat`,
  `strchr`, `strcmp`, `strcoll`, `strcpy`, `strcspn`, `strlen`, `strncat`, `strncmp`, `strncpy`, `strnlen_s`,
  `strpbrk`, `strrchr`, `strspn`, `strstr`, `strxfrm`;
- the runtime helpers the compiler calls (`rt816`: multiply, divide and modulo, and `__callr0` for calls through a
  pointer; and from 1.14 `rt816ll`, `long long`'s);
- `memcpy`'s, `memmove`'s and `memset`'s block-move stub, built on the stack for each call;
- `<far.h>`'s functions (`_fmemchr`, `_fmemcmp`, `_fmemcpy`, `_fmemmove`, `_fmemset`, `_fstrcat`, `_fstrchr`,
  `_fstrcmp`, `_fstrcpy`, `_fstrlen`, `_fstrncat`, `_fstrncmp`, `_fstrncpy`, `_fstrrchr`, `_fstrstr`), from 1.5;
- a module exporting `__oocc_model_large`, the large model's mark (9.1), which a crt0 exports otherwise;
- two modules with no functions of C's: the symbols the compiler imports for a `long long` passed to a variadic
  function (`libsrc/free/llhooks.s`: there is no `printf` here to link), and the place `-muldiv`'s start-up check
  stops at (`libsrc/free/mdfail.s`, below).

Nothing else. **Left out until oodos asks**,
because each reaches outside the library:

- `strtok` and the Annex K `_s` functions (`memcpy_s`, `strcpy_s`, `strtok_s` and the rest) reach OOCLib's
  constraint handler, and from it `abort()` and stdio. `strtok` also keeps static state. `strnlen_s` is the
  exception: it has no runtime-constraints, so it is in the library.
- `strerror` pulls in OOCLib's locale and stdio data (its `_OOCLIB_stdinit`).
- cc65's extras (`strdup`, `stricmp`, `strnlen`, `bzero` and the rest, one module) need `malloc` and `toupper`.

A program that calls one of them fails to link against this library alone ("Unresolved external"), rather than
pulling in a system layer. `test/oocc/free/link.sh` checks that every import of every module is met within the
library.

**Linking it.** Compile with `cc65 --model large` (oocc 1.0's `--data-model large`, removed in 1.6), and link with your own config and entry:

```
ld65 -C oofs.cfg -o OOFS.BIN head.o fs.o cpm.o ... lib/oocc-free-large.lib
```

oocc ships no config for it. The config places `LIBCODE` (the library's code) beside the image's code, and
`RODATA`, `DATA` and `BSS` together in one bank, the data bank, up to 65,535 bytes (spec 9.3). The entry does what
a crt0 would, then calls the C by `JSL`:

- it puts `RODATA` and `DATA` in place if a loader hasn't, and zeroes `BSS`;
- it sets D to a direct page of at least 64 bytes and DBR to the data bank;
- the CPU is as spec section 1 has it at every call: native mode, A, X and Y 16 bits (M and X clear), decimal
  clear;
- the stack is in bank 0, and its memory may be executed: `memcpy`, `memmove` and `memset` build their block move's
  stub on the stack and run it there;
- the large model's mark, `__oocc_model_large`, comes from the library, so the entry needn't export it. A `head.s`
  that exports it too is harmless but redundant: the linker then never takes the library's module for it.

`test/oocc/free/entry.s` and `free-large.cfg` are a worked example.

**With `-muldiv`** (oocc#293; [cc65](guide/cc65.md#multiply-and-divide-on-the-northbridge--muldiv)), put
`lib/muldiv.lib` before the freestanding library: `ld65 ... head.o fs.o ... lib/muldiv.lib lib/oocc-free-large.lib`.
An image has no constructors, so the start-up check is the entry's: it calls `int oocc_muldiv_check(void)` (declare
it) before any multiply or divide, and on 1, a chipset before revision 7, stops with the message `this program needs
the NorthBridge multiplier: chipset revision 7 or later` by its own means. (Should an image run the library's
constructors itself, the check's constructor stops the CPU there.)

**The guarantee** (spec 9.7): every routine reaches its data only through its arguments, the stack and the direct
page as D points to it; assumes neither DBR = 0 nor any particular D; reads no crt0 variable; and `memcpy`,
`memmove` and `memset` may be called from an interrupt handler that interrupted another call to them. The caller's
part: DBR is the calling C's data bank, D a direct page of its own (an interrupt handler's too, section 8), and the
stack in bank 0. `test/oocc/free/run.sh` holds it under run816, with D at $2A00, DBR bank 3 and buffers in four
other banks, and with a long `memcpy` interrupted by run816's `--irq`.

**MEDIUM's, `lib/oocc-free-medium.lib`** (from 1.5), is the same for an image whose C is MEDIUM (an OODOS program never
is: spec section 2): the same functions, compiled for MEDIUM (`<far.h>`'s are LARGE's routines), and a module exporting
MEDIUM's marker, `__oocc_model_medium`, and its alias `__oocc_model_small` (9.1). Compile with no model option (or
`--model medium`). The caller's part is MEDIUM's: DBR is 0 and the data in bank 0, as at every MEDIUM call, D a direct
page of its own, and the stack in bank 0. Its `memcpy`, `memmove` and `memset` move within bank 0 by an `MVN` or `MVP`
in the library's code, so they need no stub and the stack needn't be executable; an interrupted move goes on when the
handler returns, so they too may be called from a handler that interrupted another call to them. `test/oocc/free/run.sh`
holds it in MEDIUM too (`OOCC_MODEL=medium`, `free-medium.cfg`): D at $2A00, the buffers in four 8 KB windows of bank 0,
and the long `memcpy` interrupted.

## Pointers and banks

Data pointers are 24 bits (spec/abi-65816.md section 9), and every C object lies within one bank. Pointer arithmetic
keeps a pointer within its bank: **a pointer walked past a bank's end wraps to that bank's start** (spec 9.5), not
into the next bank. Walking a pointer through one object is always safe, since no object crosses a bank. Arithmetic
that steps from one bank's memory into another's isn't.

ld65 gives a data segment that is a whole number of pages one byte more, so that no object ends on its bank's last
byte wherever OODOS loads it (spec 9.3); a segment of exactly a bank of BSS is the one exception (below).

**In hand-written assembly**, ld65 finds what to relocate by linking each field again with every segment moved a page, a
bank and to the last page of its bank (a bank-aligned segment only a bank and two banks, the only places the loader puts
it). A field that uses an address other than as a high byte, a bank byte or a 24-bit address can look constant at all of
those, and be written unrelocated: `^sym >> 1` is one, for a page-aligned `sym` (for a bank-aligned one, moved two
banks, it changes and is refused). Compiler output never does this, and mk816.py (oodos's retired writer, at the pinned
oodos) has the same limit.

## Bank-aligned programs: --bank-align

```
cl65 -t oodos -O --bank-align -o HELLO.816 hello.c
```

links by `cfg/oodos-bank.cfg` in place of `oodos.cfg`: the same layout with every segment **bank-aligned**, at a
bank's start wherever OODOS loads it. An address within a bank-aligned segment then has the same low 16 bits wherever
it is, so ld65 writes no relocation for a 16-bit address into it, or for its high byte; only bank bytes and 24-bit
addresses are relocated. The program has fewer relocations, and loads faster.

**The cost:** each segment takes a bank's start. A program of three segments (its code, the library's and its data)
needs three banks whose first pages are free, where a page-aligned segment fits in any free pages of any bank. So
it is off by default: use it for a program loaded often whose memory is not tight. Its layout is otherwise
`oodos.cfg`'s, and a layout of your own can do the same (below, **Alignment**).

## Layouts of your own: ld65's o816 format

`lib/oodos.cfg` is one layout; ld65 writes a `.816` from any config whose output file has `format = o816` (`FILES`)
and a `FORMATS` line naming the entry, and optionally the data bank, the stack and the direct page:

```
FILES   { %O: format = o816; }
FORMATS { o816: entry = start, databank = M_PROG; }
```

Each memory area of the file that holds bytes is one `.816` segment, which OODOS loads into a bank of its choosing
and relocates (`start` is only the link's address; it must be on a page). An empty area is left out.

- **Its kind.** An area of type `ro` is a code segment, one of type `rw` a data segment, or a BSS segment if none of
  it is in the file (only BSS, which the loader zeroes). **The area that holds the entry is a code segment, whatever
  its type.** So a program in hand-written assembly can be one `rw` area holding its code, constants, data and BSS,
  with the data bank its own (DBR = PBR), as oodos's `prog1.cfg` is:

  ```
  MEMORY {
      ZP:     start = 0,       size = $100,   type = rw, file = "";
      M_PROG: start = $100000, size = $10000, type = rw, file = %O;
  }
  FILES   { %O: format = o816; }
  FORMATS { o816: entry = start, databank = M_PROG; }
  SEGMENTS {
      ZEROPAGE: load = ZP,     type = zp;
      CODE:     load = M_PROG, type = ro;
      RODATA:   load = M_PROG, type = ro;
      DATA:     load = M_PROG, type = rw;
      BSS:      load = M_PROG, type = bss, define = yes;
  }
  ```

- **Alignment.** A segment is placed on a page, anywhere in its bank, unless it is **bank-aligned**, at a bank's
  start. A segment is bank-aligned when its area is a whole bank (65,536 bytes), or when the **segment at its area's
  offset 0** (its first, with bytes) has `align = $10000` in the config or `.align $10000` in the source. For a
  segment smaller than a bank
  whose data must start a bank (code and data apart, say), put the alignment on its area's first segment:

  ```
      RODATA:  load = DATA, type = ro, define = yes, align = $10000;
  ```

  A 16-bit address into a bank-aligned segment, and its high byte, get no relocation: the loader can't change them.

  The loader keeps only those: an alignment that divides a page (1, 2, 4 ... `$100`) is kept wherever the segment
  goes, and a bank's at the area's offset 0. **Every other alignment is refused** by ld65, from the config or the
  source alike: one from `$200` to `$8000`, or one that doesn't divide a page such as 3 ("the loader keeps a page's
  alignment at most"); a bank's on a segment that isn't at its area's offset 0; and a segment that doesn't sit on
  its own alignment within its area (a source's `.align $100` on a segment that the config leaves 3 bytes in, which
  ld65 itself only warns of). `align_load` doesn't apply: a `.816` segment is loaded where it runs, so a segment
  with different `load` and `run` areas is refused.

- **Size and the pad.** An area holds at most a bank. **Every `rw` area whose bytes in memory are whole pages gets one
  byte of BSS more** (spec 9.3, above), so such an area is at most 65,535 bytes. That includes an area holding the
  entry, code and data together: its `.816` segment is then one byte bigger than oodos's `mk816.py` (retired, at the
  pinned oodos) writes for the same layout. The one exception is an area of exactly 65,536 bytes of BSS alone (none of
  it in the file) that no C module has bytes in: a buffer of a whole bank, for hand-written assembly, isn't padded. A
  whole bank of C's BSS is padded, and so refused ("holds 65537 bytes"), since its last object's end would wrap to the
  bank's start.

`test/oodos/ld65.sh` builds oodos's own ca65 programs this way (`test/oodos/prog1-o816.cfg` and `prog816-o816.cfg`),
and compares them with oodos's `mk816.py`'s, at the pinned oodos (oodos has since retired it: oocc's ld65 writes
every `.816`).

## Building a program on the OO-2 itself

From OODOS 2.18 the system card carries the compiler, the assembler and the linker in `SYSTEM:/System/Commands`,
and what they need in `SYSTEM:/System/Library`, where they look by default. There is no one-step driver (no `cl65`
on the OO-2): a program is built in three steps, from the folder its source is in, with no paths given:

```
CC65 -t oodos -O -o HELLO.S HELLO.C
CA65 -t oodos -o HELLO.O HELLO.S
LD65 -t oodos -o HELLO.816 HELLO.O oodos.lib
HELLO
```

`CC65` compiles the C to assembly, `CA65` assembles it, and `LD65` links it with the library by `oodos.cfg` (the
`-t oodos` of each step), as `cl65 -t oodos -O -o HELLO.816 hello.c` does on the host. For a program of several
files, compile and assemble each, and give every `.o` to `LD65`. `-I`, `-L`, `--cfg-path` and the variables below
still come first, so a header or library of your own is found before the system's.

`SYSTEM:/System/Library` holds:

| Folder | What | For |
|---|---|---|
| `include/` | the C and Objective-C headers, as the tree's `include/` (`Foundation/`, `objc/` and the rest) | CC65 |
| `asminc/` | the assembler's macro packages and includes (the compiler's output asks for `longbranch`) | CA65 |
| `lib/` | `oodos.lib`, the library a program for OODOS links | LD65 |
| `cfg/` | `oodos.cfg`, the link config `-t oodos` reads, and `oodos-bank.cfg` (`--bank-align`'s) | LD65 |

`make oodos-library` (after `make bin lib`) writes that tree as `oodos/Library/`, beside `make oodos-tools`'s
`.816` files; oodos's card rule copies it to `SYSTEM:/System/Library` and the three programs to
`SYSTEM:/System/Commands`. `test/oodos/lib.sh` builds a program on the card so, in the three steps with no paths,
and runs it (oocc#276).

## ca65 and ld65 on the OO-2

The assembler and the linker build as OODOS programs too, from the same sources as the host's:

```
make oodos-tools        # after make bin lib: oodos/CA65.816, LD65.816 and CC65.816, each with its map
```

`src/oodos-tools.sh` compiles every module with `cc65 -t oodos -O` (LARGE), places each file's code in one of
`oodos.cfg`'s code segments (`--code-name`, the largest files first, at most 61,440 bytes a segment), and links with
`lib/oodos.lib`. The same tree gives the same `.816` files, and their banner is the host tools'. Each takes four code
segments of its own and the library's, and about 40 KB of the data bank:

| Program | File | Code (its own and the library's) | Data (RODATA, DATA, BSS) |
|---|---|---|---|
| CA65.816 | 298,485 bytes | 218,423 bytes | 38,911 bytes |
| LD65.816 | 238,273 bytes | 184,426 bytes | 42,133 bytes |

They link with `oodos.cfg`'s 4,096-byte stack, of which `test/asm` uses at most about 720 bytes. (Measured at the
change that added them; measurements, not limits.)

They take the host tools' options and write the same files: the same images, listings and messages, and objects that
differ only in the time they were assembled. **They find their folders as the host's tools do** (OODOS 2.14 and later):
after what the command line gives (`-I`, `-L`, `--cfg-path`), first from the variables `OOCC_ASMINC`, `OOCC_LIB`,
`OOCC_OBJ`, `OOCC_CFG` and `OOCC_HOME`, then in `SYSTEM:/System/Library` (built in, as the host's tools have their
install folder; see above), then beside their own program, by `argv[0]`. The host's layout works as it is, on any volume:
the programs in `OOCC/BIN`, beside `OOCC/ASMINC` (ca65's macro packages, for the compiler's `.macpack longbranch`),
`OOCC/CFG`, `OOCC/LIB` and `OOCC/INCLUDE`. A folder named `BIN`, in any case, means its parent; any other folder is
searched itself, so the programs may also sit in a flat folder beside `ASMINC`, `CFG` and `LIB`. With `asminc/`, `cfg/`
and `lib/` copied to `T:/OOCC`, and the programs to `T:/OOCC/BIN`, no `-I` or paths are needed, from any folder:

```
T:/OOCC/BIN/CA65.816 -t oodos -o HELLO.O HELLO.S
T:/OOCC/BIN/LD65.816 -t oodos -o HELLO.816 HELLO.O oodos.lib
```

For another layout, set `OOCC_HOME` (`SET OOCC_HOME=T:/TOOLS`) or the other variables, or give `-I`, `-C` and paths
as before. On an OODOS before 2.14, which gives a program neither its path nor an environment, nothing is searched
but the current folder: give `-I`, `-C` and paths. Their messages name them as the host's do (`ca65:`, `ld65:`).

Their messages are plain ASCII with no colour, as the host's tools print with `--no-utf8 --color off`: the OO-2's
console text is Latin-1, so quotes in a message are `'` and not UTF-8's curly ones, and the console doesn't
interpret ANSI escapes. `--color on` still colours them, for a terminal on COM1. The host's tools still default to
UTF-8 and to colour on a terminal.

**Speed, at 10.23 MHz** (cycles on the emulated OO-2, from the program's start to its exit, the load from the volume
included):

| Work | Cycles | Seconds |
|---|---|---|
| Loading either program and exiting (`-V`) | 50-100 million | 5-10 |
| ca65, a 3,861-line `.s` (cc65's output for `test/corpus/ref/yacc.c`) | 1,057 million | 103 |
| ca65, a 5,923-line `.s` (`src/ld65/exports.c`) | 1,763 million | 172 |
| ld65, linking yacc with `lib/oodos.lib` (36 KB out) | 2,047 million | 200 |

Loading a tool costs about 340 cycles a byte of its file, and creating a file about 13 million cycles, so a small
assembly is mostly those: ca65 on test/asm's small sources takes a median of 224 million cycles, ld65 142 million.
ld65's time with `oodos.lib` goes mostly to reading the library's modules.

**Limits.** One C object is at most 64 KB under OODOS, so a table that grows with the input (a `Collection` of
pointers holds at most 16,382) limits one source file to roughly 25-45 KB of code. `test/oodos/asm.sh` checks them
(below).

## cc65 on the OO-2

`make oodos-tools` builds `oodos/CC65.816` too: the compiler, from the same sources as the host's, linked the same
way (LARGE, its code in nine banks of its own and the library's), with OODOS's largest stack, 16,384 bytes. Since
1.16 (oocc#265) its modules are compiled with `--far-rodata` and it is linked by `src/oodos-tools.cfg`, `oodos.cfg`
with one memory area more for `FARRODATA`, so its own read-only data is outside its data bank. Its
flags are 32 bits in types of their own, so they keep their high bits where `unsigned` is 16. Over cc65's test
corpus it writes what the host's cc65 writes, but for one file past a limit below, and `test/oodos/cc.sh` checks
that. As with ca65, it finds `include/` by `OOCC_INC` or `OOCC_HOME`, then in `SYSTEM:/System/Library/include`,
or beside itself (`OOCC/INCLUDE` for
`OOCC/BIN/CC65.816`), on OODOS 2.14 and later; on an older OODOS give `-I`:

```
T:/OOCC/BIN/CC65.816 -t oodos -o HELLO.S HELLO.C
```

**Limits.** Line numbers are 16 bits on the OO-2 (cc65's and ca65's `unsigned`), so a source file, with its
includes counted apart, has at most 65,535 lines; a `#line` past that is reported wrong. Its stack is OODOS's
largest, and a deep enough expression or statement nesting can still reach its bottom. No block of memory is more
than a bank, so cc65's lists (its collections, a function's code among them) keep their items in chunks of
4,096 once they have more, and a list holds at most 61,440: a function whose code, before `-O`, is more lines than
that stops with "Out of memory". A string is at most 32,768 bytes (its length is an `unsigned`), so a line, once
its macros are expanded, is too: a longer one stops with "Out of memory - a string of more than 32768 bytes".
test/oocc/err/bigfunc.c, whose body expands to one line of 139,267 bytes, stops so where the host refuses its
function for its size.

`test/oodos/cc.sh` runs CC65.816 as `asm.sh` runs the assembler: each compile on the OO-2 against the same command
run by the host's cc65 on a copy of the same files, the messages, exit and output compared. The gate runs a subset
(`OOCC_OODOS_CC=subset`: test/oodos's C files, test/corpus/val/float-const-convert.c, test/oocc/err/fpcast.c and,
since 1.14, the `long long` tests cc.sh lists; about a minute and a half on 16 CPUs when it was 7 runs, before
those); `OOCC_OODOS_CC=all` adds test/oocc/c/llongtable.c, the corpus and test/oocc/err, about half an hour there
by the same measurement. Its one expected difference is bigfunc.c's,
by the string limit above: cc.sh checks that run against that message and says it ran as expected. `util/selfhost/cc65-oo2.sh` compiles,
assembles and links test/corpus/ref/yacc.c on the OO-2 and reports each step's time, heap and stack: run by hand,
outside the gate. The heap is read from outside by the harness (`oodosrun -m`, doc/guide/profile.md), so the
programs measured are the ones `make oodos-tools` builds and their runs are unchanged by it.

## The test suites under OODOS

`test/oodos/suites.sh` runs cc65's `test/corpus/val` and `test/corpus/ref` as OODOS programs, built by
`cl65 -t oodos -O`, on the pinned OODOS card in the emulated OO-2. RUNNER.816 runs them by `PROC_RUN`. They are compared as the native suites
compare them: exit 0, and `test/corpus/ref`'s output against gcc's.

- **Skips.** The large model's own skips (`val.sh --skips`, `ref.sh --skips`), with OODOS's three lists:
  - Four heap tests are run and must still fail, since OODOS's heap meets the allocation they expect to fail.
  - pptest3, whose result depends on a stray bank, isn't run.
  - bss-name-decl, whose result depends on where the loader puts the data segment in its bank, isn't run.
- **Batches.** The programs go in batches, a volume and a boot each, run at once. A run has 1,000,000,000 cycles.
  A hang is reported, and the harness boots again and goes on.
- **fsck.** Each volume is unmounted after its runs and must be clean to `fsck.oofs`.
- **In the gate.** The gate is on the runner, on x86-64, and runs a sample: every fourth of `test/corpus/val`'s
  programs and all of `test/corpus/ref`. That is about 4 minutes on the x86-64 build host's 4 CPUs, against about
  10 for the whole. The whole runs at the desk, which is arm64, about a minute on 16 CPUs (oocc issue 286).
- **What the sample leaves out.** The sample omits the stale checks that run programs: the large model's four and
  OODOS's four heap tests, run as expected failures. The desk's runs, on arm64, run them.

`test/oodos/asm.sh` runs CA65.816 and LD65.816 the same way, on `test/asm`'s own commands: each command `make -C
test/asm` runs, in its own folder (RUNNER.816's `cd` lines), against the same command run by the host's tools on a
copy of the same files (given `--no-utf8 --color off`, as the OODOS programs start without UTF-8 or colour). Every
run's exit code and messages, and every file it writes, must be the host's; an object may differ only in its
assembly time (`test/oodos/sameobj.py`). The gate runs a subset (`OOCC_OODOS_ASM=subset`: all but most of `listing`
and `opcodes`, about 2 minutes on 16 CPUs); `OOCC_OODOS_ASM=all` runs the whole of
`test/asm`, about 9 minutes there, a third of it the eight 6,076-line listing tests.

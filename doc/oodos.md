# C programs for OODOS 2.x

oocc builds native 65816 C programs that OODOS 2.x runs: `.816` files, put on an OOFS volume and run from the
shell or by another program (`PROC_RUN`).

## Building

```
cl65 -t oodos -O -o HELLO.816 hello.c
```

`-t oodos` does the whole job:

- it compiles native 65816 code in the large data model (`--native816 --data-model large`, defining `__OODOS__`);
- it takes its headers from the native C library (`include/native816`);
- it links with `lib/oodos.lib` by `lib/oodos.cfg`;
- ld65 writes the `.816` itself.

Without `-o`, the program is named after the first source file, with `.816`. An object compiled for the small data
model doesn't link.

Every OODOS call is available through `<oodos.h>`, for what C's library doesn't do: `oodos_call(fn, arg)` and
`oodos_callp(fn, pointer)` return 0 or OODOS's error, leaving A and X in `oodos_a` and `oodos_x`.

## The stack

```
cl65 -t oodos --stack-size 1024 -o HELLO.816 hello.c      (or ld65 -D __STACKSIZE__=1024)
```

The stack can be 256 to 16,384 bytes, and is 4,096 if not given. Anything outside that range is refused at the link.

**A stack is shared memory.** OODOS gives every running program its stack, its direct page and its command line from
bank 0's one pool. A program that runs another holds its own stack while the other runs, and so on down the chain.
Don't ask for 16 KB just to be safe. Measure what the program uses, and ask for that with some room above it.
oocc's OODOS harness (`test/oodos/run.sh`) reports each run's deepest stack use. A C program that doesn't recurse
deeply or keep big arrays in its locals uses a few hundred bytes. The first test program's deepest run used 292 bytes,
OODOS's own calls included.

## The command line

`main` gets `argc` and `argv` from the command line OODOS passes:

- `argv[0]` is `""`: OODOS doesn't pass the program's name.
- Spaces separate words.
- Double quotes keep spaces inside a word, and are removed: `a "b c" d"e f"g ""` gives `a`, `b c`, `de fg` and
  an empty word.
- Nothing escapes: there is no way to put a double quote in a word.

## Files, the console and the rest

- **Files.** C's files are OODOS's (`FS_OPEN` and the rest), with paths as OODOS takes them (`NAME:/path`, or
  relative to the current folder). fopen's `x` (`"wx"`) is refused if the file exists. `rename` to another volume
  fails with `EXDEV`. OODOS's errors appear as errno's (`ENOENT`, `EEXIST`, `ENOTDIR`, `EISDIR`, `ENOTEMPTY`,
  `ENOSPC`, `EROFS`, `ENOMEM`, `EINVAL`, `EBUSY`, `EMFILE`; anything else `EIO`), and `strerror` gives their words.
- **The console.** `stdin`, `stdout` and `stderr` are the console. `\n` goes out as CR LF. Input comes a line at a
  time, echoed: Backspace takes a character back, Return ends the line as `\n`, and Ctrl-D at a line's start is the
  end of the file. So is ^Z ($1A), anywhere in a line: what was typed before it is read first, then the end of the
  file. From OODOS 2.3, a program whose input is redirected from a file gets ^Z past its end. `clearerr(stdin)` reads
  on.
- **Time.** `time()` is the real-time clock's local time, counted as if it were UTC. `clock()` counts milliseconds
  since the program started (`CLOCKS_PER_SEC` is 1000).
- **Ending.** `exit()` and main's return run the `atexit` functions, flush and close the streams, and end the
  program with the status as its exit code.
- **The heap.** `malloc` takes memory from OODOS as the program needs it, 4 KB at a time. A block bigger than that
  gets memory of its own, up to a bank: at most 65,529 bytes. Everything is freed when the program ends.

## Pointers and banks

Data pointers are 24 bits (spec/abi-65816.md section 9), and every C object lies within one bank. Pointer arithmetic
keeps a pointer within its bank: **a pointer walked past a bank's end wraps to that bank's start** (spec 9.5), not
into the next bank. Walking a pointer through one object is always safe, since no object crosses a bank. Arithmetic
that steps from one bank's memory into another's isn't.

ld65 gives a data segment that is a whole number of pages one byte more, so that no object ends on its bank's last
byte wherever OODOS loads it (spec 9.3).

**In hand-written assembly**, ld65 finds what to relocate by linking each field again with every segment moved a
page, a bank and to the last page of its bank. A field that uses an address other than as a high byte, a bank byte or
a 24-bit address can look constant at all of those, and be written unrelocated: `^sym >> 1` is one. Compiler output
never does this, and mk816.py has the same limit.

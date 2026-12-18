# run816's host I/O: the mailbox

oocc C1(e2) ([plans/c1e2-hostio.md](https://github.com/jeffersonjhunt/oocc/blob/0010a4df45cbbf2ec332bf068e609e6c33c7035b/plans/c1e2-hostio.md)). How a program running in run816 (`util/run816`) reaches the host: files,
stdin, stdout, stderr, the time and its arguments. The native C library's system layer
(`libsrc/sys`) is the one user; this is the contract between the two, and nothing else of the library
depends on run816.

## The mailbox

32 bytes at `$0F:FF00`, the top of bank 15. All values are little-endian.

| Offset | Size | Field | Written by |
|---|---|---|---|
| 0 | 1 | `go`: nonzero while a request waits | the program sets it, last; run816 clears it, last |
| 1 | 1 | `op` (below) | program |
| 2 | 2 | `fd`: a handle; `open`'s mode; `seek`'s handle in the low byte and `whence` in the high | program |
| 4 | 3 | `buf`: a 24-bit address | program |
| 7 | 3 | `buf2`: a second 24-bit address (`rename`'s new name) | program |
| 10 | 2 | `n`: a length in bytes | program |
| 12 | 4 | `off`: `seek`'s offset, signed | program |
| 16 | 4 | `result`: as each op says; -1 (`$FFFFFFFF`) on failure | run816 |
| 20 | 2 | `err`: on failure, the error, as oocc's `errno` values (POSIX's numbers as Linux has them, `include/ooclib/_OOCLIB_config.h`); 0 on success | run816 |
| 22 | 10 | reserved | |

**The exchange.** The program writes `op` to `off` (offsets 1-15), then sets `go` to 1, then reads `go` until it
is 0; then `result` and `err` hold the answer. run816 runs the CPU in slices of 2,000 cycles and, after each,
serves the request if `go` is nonzero: it reads the fields, does the work, writes `result` and `err`, and clears
`go`. A request therefore costs the program the rest of a slice, about 1,000 cycles on average, spent spinning
(counted against `-x`). A request left waiting when the program stops is not served.

A program must not otherwise use `$0F:FF00`-`$0F:FFFF`. The native layout (`cfg/run816.cfg`) keeps
the image in banks 1 and 2.

## The operations

| `op` | Name | Fields | `result` |
|---|---|---|---|
| 1 | write | `fd`, `buf`, `n` | the bytes written |
| 2 | read | `fd`, `buf`, `n` | the bytes read; 0 at the end of the file |
| 3 | open | `buf`: the name, NUL-ended; `fd`: the mode, OOCLib's flags (`_OOCLIB_FREAD` 8, `_OOCLIB_FWRITE` 16, `_OOCLIB_FAPPEND` 32, `_OOCLIB_FRW` 64) | a handle, 3 to 15 |
| 4 | close | `fd` | 0 |
| 5 | seek | `fd` (low byte), `whence` (high byte: 0 set, 1 current, 2 end), `off` | the new position |
| 6 | remove | `buf`: the name | 0 |
| 7 | rename | `buf`: the old name; `buf2`: the new | 0 |
| 8 | time | none | the host's time in seconds since 1970, unsigned |
| 9 | args | `buf`, `n`: room for argv | `argc` (below) |

Any other `op` fails with `EINVAL`.

- **Handles.** 0, 1 and 2 are run816's stdin, stdout and stderr. Writes to 1 and 2 go through run816's stdio, so
  they keep their order with bytes written to the ACIA. A program may close 0-2; run816's own streams stay open.
  Reading 1 or 2, or writing 0, fails with `EBADF`; so does any handle not open. At most 13 files are open at
  once (`EMFILE` after).
- **Exclusive creation** isn't offered: `tmpfile()` checks that a name is free, then creates it, so two programs
  in one folder at once could choose the same name. The test scripts run each program in a folder of its own.
- **Names** are host paths, relative to run816's working directory, as sim65's are; at most 1,023 bytes
  (`ENAMETOOLONG`). Files are opened in binary: no byte is changed.
- **Modes**, by the first of these flags set: `_OOCLIB_FREAD`, read only, the file must exist; `_OOCLIB_FAPPEND`,
  write only at the end, created if it isn't there (OOCLib's `"a"` sets `_OOCLIB_FWRITE` too); `_OOCLIB_FWRITE`,
  write only, created or truncated. With `_OOCLIB_FRW`, read and write.
- **Seek** fails with `ESPIPE` on 0-2, and with `EOVERFLOW` past 2^31 - 1.
- **args** writes argv at `buf`: `argc` 16-bit pointers (within `buf`'s bank; LARGE's crt0 widens them to 24 bits for
  `main`), a null pointer, then the strings, NUL-ended. `argv[0]` is the image's name as run816 was given it; the rest
  are the words after it. If they don't fit in `n` bytes, or would cross out of `buf`'s bank, run816 stops with a
  message on stderr and exit 255: a program must not run with fewer arguments than it was given. (The native library's
  buffer is 256 bytes, `libsrc/sys/sys.c`.)
- **Addresses** `buf` and `buf2` are 24-bit, so a request can name any bank; the native library's MEDIUM data is in bank
  0 (spec/abi-65816.md section 2), so its requests give bank 0; LARGE's (section 9) give the data's own bank.

## Errors

run816 maps the host's error to oocc's number by name (`ENOENT` is 2 whatever the host calls it); one it doesn't
know is `EIO` (5).

# oocc's source style

The rules the style checks enforce, and the essentials of how oocc's sources are written. They come from cc65's
Contributing.md, which oocc no longer carries; the code from cc65 is written this way, and new code follows it.

## What the checks enforce

`make checkstyle` and `make sorted` run the scripts in `ci/style/`; `ci/check.sh` runs both on every check. They
look at `.c`, `.h`, `.s`, `.inc`, `.cfg`, `.mac`, `.asm`, `.sgml` and `Makefile` sources (test/ is left out of
the spaces check).

- **Line endings:** LF only (`lineendings.sh`).
- **No TABs:** they are expanded to spaces (`tabs.sh`).
- **No spaces at the end of a line** (`spaces.sh`).
- **A newline at the end of every file:** no dangling last line (`lastline.sh`).
- **No executable bit** on a source file (`noexec.sh`). The check is run on a local-disk export, since some host
  mounts report every file as executable.
- **Sorted tables:** the tables the compiler and assembler search with `bsearch`, between `/* BEGIN SORTED.SH */`
  and `/* END SORTED.SH */` and in the opcode table, stay sorted (`sorted.sh`, `sorted_opcodes.sh`).
- **No 6502 module uses `sp`** (`make checksp`, `checksp.sh`, over the 6502 libraries' objects).

## The essentials

- **Every source file starts with its notice:** oocc's own say "oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE,
  under the zlib licence (LICENSE)", then what the file is. A file from cc65 keeps cc65's notice unchanged and adds
  a line saying it is altered for oocc. OOCLib's files keep PDCLib's notices, and each derived from PDCLib says so (libsrc/ooclib/README.md). See `licenses/`.
- **Indentation** is four spaces a level.
- **C** is C89 with a few C99 things (`stdint.h`), and compiles with no warnings (`ci/check.sh` builds with
  `-Werror`). A warning is fixed, not hidden by a cast. Comments are `/* */`, never `//`.
- **Functions:** a space between a function's name and its parameter list; the comment that says what it does sits
  between its declaration and its body:

  ```c
  int foo (int bar)
  /* Add 1 to bar, and return the result */
  {
      return bar + 1;
  }
  ```

- **Blocks:** declarations at the start of a block, then a blank line; braces always, even for one statement, the
  opening brace on the line of its `if`, `for` or `while`.
- **Pointers:** the asterisk with the type: `char* nextLine (FILE* f);`.
- **Headers:** a prototype on one line, no `extern`, followed by its comment and a blank line.
- **Assembly:** mnemonics in lower case, their official names; hex constants with upper-case letters; fields start
  at multiples of eight columns, and comments to the right of instructions are aligned.
- **Library names:** a non-standard name a library source exports or a header declares starts with two
  underscores in C, or three in assembly, unless only a non-standard header declares it.
- **Commented-out code:** none, or a comment says why. To leave code out, use `#if 0`.

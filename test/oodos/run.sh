#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc C6(a): programs built by cl65 -t oodos run under OODOS 2.x on the emulated OO-2 (plans/c6-oodos-programs.md,
# part 6). The OODOS card card.pin names (ci/fetch-card.sh), its kit of ooe-6502 at util/run816/ooe-6502.pin,
# and an OOFS volume made by mkfs.oofs and oofs (built from oofs at util/run816/oofs.pin, as oodos's own tests make
# theirs) holding RUNNER.816 (runner.c), FIRST.816 (first.c), LIST.TXT (below) and DIR/IN.TXT. The harness
# (harness.cpp) boots the card, mounts the volume and has RUNNER run LIST.TXT's lines, each by PROC_RUN, typing the
# echo run's line and Ctrl-D. What COM1 says must be what the same two sources built by the host's gcc say, run the
# same way in a host folder holding the same files (runner.c's host build: fork and exec, argv[0] the T:/ path, the
# command line split by crt0's rules, coded apart), stdin the echo run's line. The deepest stack each run used is
# printed, every run's start must have been found for it, and a run whose stack was used to its last byte fails.
# The volume, unmounted after the runs, must be clean to fsck.oofs (from the oofs pin).
#
# POSIX.816 (posix.c) checks oodos.lib's POSIX functions (getcwd, chdir, stat, access, isatty, utime, getpid,
# realpath, spawnvp and spawnv), run from the volume's root, and runs FIRST.816 twice by spawnvp; its host build runs
# the host's FIRST.816 by fork and exec, and the two are compared in the same way. FILES.816 (files.c; oocc#174) checks
# its POSIX file calls (open, read, write, lseek, close, unlink, remove, mkdir and rmdir) and their errno's, their
# descriptors shared with stdio's streams (fileno), and One Off Doom's and Wolfenstein's patterns (a file read in
# pieces by lseek, a save written and read back, a failed one removed); compared with its host build in the same way.
# STREAMS.816 (streams.c; oocc#177) checks fread and fwrite of requests at least as large as a stream's buffer, which go
# straight to FS_READ and FS_WRITE: mixed with small ones, with fseek, ftell and ungetc, on update and append streams,
# 65,535 bytes at once, and a buffer that crosses a bank; compared with its host build in the same way. DESIG.816
# (desig.c; oocc#122) prints designated initializers and compound literals: the issue's examples, elements out of
# order, a nested designator, an array sized by its designators, and literals set again on each pass of a loop;
# compared with its host build in the same way. FARRO.816 (farrodata.c and farrodata_ext.c; oocc#265) is built with
# cc65 --far-rodata and linked by src/oodos-tools.cfg, as CC65.816 is, its read-only data in FARRODATA, a bank of its
# own, outside the data bank; it reads that data by name in each way the compiler reaches it (farrodata.c says which),
# and is compared with its host build in the same way. Its map must hold FARRODATA, so that the reads are far ones.
#
# SPLIT.816 is the code split's program (plans/code-split.md; test/oocc/split.sh --gen writes it): one file with
# more code than a bank, which the compiler splits across code segments. Its .816 must have more than one code
# segment, and it runs from the same list, compared with the host's in the same way. SPLIT9.816 is the same file
# split at 16 KB (cl65 --code-bank-limit 16384), so its code goes on past CODE4 into oodos.cfg's CODE5 and on: it must
# have more code segments than CODE to CODE4 and LIBCODE, and it runs and is compared in the same way.
#
# The lean start's programs (plans/lean-start.md) run from the same list, in LEAN/, and are compared with the host's
# in the same way: test/oocc/lean/*.c (printf's output with no newline at the end; exit(3) with an atexit function;
# a write only an atexit function makes; a file written and never closed, and CAT, test/oodos/lean/cat.c, run after
# it to show what it holds; main(void) returning 7), and test/oodos/lean/'s argv printer and clock(). RET7's map must
# hold no stdio (fclose), heap, system layer or argv start-up; ARGS's must hold the argv start-up, and its argv[0]
# must be its T:/ path, the one OODOS gives from 2.14 on and the host runner gives too (oocc#241; env.sh checks it more
# ways). The POSIX
# file calls' (oocc#174) are a module each: OWNCLOSE (test/oodos/lean/ownclose.c), with a close() of its own, calls
# remove(), and its map must hold no close.o of the library's (One Off Doom's D10: remove's unlink was in one module
# with close, and the link failed); WRITEONLY's map, a write() alone, none of open.o, read.o, lseek.o, close.o,
# unlink.o, mkdir.o and rmdir.o; READFILE's, open, read, close and write, no lseek.o, unlink.o, mkdir.o, rmdir.o or
# remove.o, and open.o, read.o and close.o (so the checks above look at a real map). HEAPBANK
# (test/oodos/lean/heapbank.c) leaves its data bank one free page and no run of 16, and malloc's first arena must be
# that page (heap.c's step down). MEMALIGN (test/oodos/lean/memalign.c) takes posix_memalign's blocks at an arena's
# edge, and bank 0's low page must not change (plans/memalign.md). HEAPMAX (test/oodos/lean/heapmax.c) checks
# that malloc (_heapmaxavail ()) succeeds and a byte more fails, after a range of allocations and frees (one leaving a
# free block of 4,084 bytes) and with OODOS's memory taken, some given back (plans/heapmaxavail.md). HEAPRAND
# (test/oodos/lean/heaprand.c) runs a random mix of malloc, calloc, realloc, posix_memalign and free twice, each
# block's bytes checked, and the heap must hold the same from OODOS after both. MEMGAP (test/oodos/lean/memgap.c)
# takes posix_memalign's blocks of 1 to 10 bytes at alignments 16 to 256 from every start a block can have (HEAPRAND
# at seed 7 found such a block trimmed past its arena), and the heap must come back as it was. HEAPTOP
# (test/oodos/lean/heaptop.c; oocc#80) checks the heap's top, the arena's free end that malloc cuts its blocks from:
# a free next to it moves it back, realloc grows into it in place, posix_memalign next to it gives its gap and end
# back, _heapmaxavail is exact with it partly used, malloc(0) and free(0) change nothing, and ENOMEM leaves the heap
# usable. GETCMIX
# (test/oodos/lean/getcmix.c) reads a 7,000-byte file by getc, fgetc, fread, fgets and ungetc in turn, across its
# buffer's refills, every byte and ftell checked, then EOF, feof, ferror, ungetc and clearerr at its end.
#
# HANG.816 (hang.c) checks the harness's hang check, below the main list on a volume of its own: a program that
# stops the CPU and one that loops must each be reported as a hang and gone on from, and oodosrun must end.
#
# ABORT.816 (abort.c; oocc#196) checks abort(), raise(SIGABRT) and SIGABRT's handlers, on a volume of its own and
# against abort.txt, not the host's (the host's abort() ends by a signal, with no message): abort() with no handler
# says SIGABRT's message and ends with 1, not by a fault; with a handler that returns it ends with 1 too; raise() with
# one returns; a handler left by longjmp is back at setjmp from abort() and from raise(); and a second abort() after
# that takes the default, the handler reset to SIG_DFL when it was called.
#
# SHORTOUT.816 (short_stdout.c; oocc#200), test_short_stdout, on a volume of its own and against short_stdout.txt:
# stdout redirected (PROC_STDIO) to a file on a volume it fills, printf until it fails: printf negative, ferror(stdout)
# set, errno ENOSPC, write(1, ...) short or -1 with ENOSPC, and the file a leading part of what was printed.
#
# STDIOERR.816 (stdio_errors.c; oocc#225), on a volume of its own and against stdio_errors.txt, by the same full volume:
# stdio's error paths. test_stdio_fwrite_lbf_short_flush: a line-buffered fwrite whose flush the volume cuts short,
# the rest written once room is made, each byte once. test_stdio_vfprintf_failed_flush: a printf whose conversion's
# putc fails its flush is EOF, and its verbatim bytes after it aren't stored past the buffer.
# test_stdio_clearerr_after_failed_flush: stdout's buffer full and its flush failed, then clearerr, fputc, puts and
# printf: each EOF, and nothing stored past the buffer.
# test_stdio_fclose_failed_flush: fclose whose flush fails, or whose close does (a handle the errors stream was,
# short), is EOF, and the stream closed: its handle EBADF, and fopen a stream round after round.
#
# CONDES.816 is test/oocc/condes/main.c and other.c (oocc#116): a constructor in each, run by crt0 before main(), one
# of them calling malloc() and printf(); compared with the host's build (gcc's constructors) in the same way.
#
# LLPRINT.816 and LLSCAN.816 are test/oocc/c/llprintf.c and llscan.c (oocc#216): printf's and scanf's 64-bit
# conversions, strtoll's and the rest; compared with the host's build in the same way. DIVS.816 is
# test/oocc/c/divs.c (oocc#210): div, ldiv and lldiv, their results by value; compared in the same way.
#
# OBJC.816 is test/oocc/objc/ (oocc#118, oocc#4's done-when; oocc#183): an Objective-C program of two modules, its
# classes, categories and protocols constant in the .816's OBJC segment (lib/oodos.cfg), sent +load and messages
# through oodos.lib's runtime, and its object API (oocc#184); its classes from source, base.m's and asub.m's, their
# records the front end's (oocc#186), its sends message expressions (oocc#117); oocc#187: its categories (base.m's and
# sub.m's) and protocols from source too, with proto.m's checks; oocc#188: NSObject's methods, the counts of owners
# and the autorelease pools (nsobject.m, refcount.m and pool.m), NSObject and NSAutoreleasePool oodos.lib's, objects
# freed and the heap back where it was; oocc#248: @autoreleasepool blocks drained on each way out (arpool.m);
# oocc#189: NSString, NSMutableString and @"..." literals (strings.m, and since oocc#267 one of nsobject.m's, against
# strings.c's values by the C library);
# compared with the host's build (base.c, asub.c, sub.c, proto.c, nsobject.c, refcount.c, pool.c and arpool.c, their
# methods in C, foundation.c, the two classes' twin, and host.c, the records and a runtime in C) in the same way.
#
# DATABANK.816 (databank.c; plans/o816-layouts.md) is linked by lib/oodos.cfg with `align = $10000' on RODATA, so
# that its data segment is bank-aligned: it says whether its code and data are in different banks and its data at
# its bank's start, from its own addresses, and is compared with the host's in the same way. BANKS.816 is the same
# program linked by cl65 -t oodos --bank-align (cfg/oodos-bank.cfg; plans/o816-bank-relocs.md): every segment of it
# must be bank-aligned, and it says the same.
#
# Usage: test/oodos/run.sh BINDIR [OUTDIR]     OUTDIR keeps COM1's text, the host's and the stack lines
set -e
# No host time in what is made here (oocc#106): ca65, cc65, ar65 and (from oofs#8) oofs record SOURCE_DATE_EPOCH's
# time, 2026-12-04 12:00:00 UTC (the harness's clock), unless it is set already
export SOURCE_DATE_EPOCH="${SOURCE_DATE_EPOCH:-1796385600}"
[ $# -ge 1 ] || { echo "usage: $0 BINDIR [OUTDIR]" >&2; exit 2; }
BIN=$(cd "$1" && pwd)
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../.." && pwd)
[ -f "$R/lib/oodos.lib" ] && [ -f "$R/lib/oodos.cfg" ] ||
    { echo "no lib/oodos.lib: build it with make lib" >&2; exit 2; }
OOFS=$(sh "$R/ci/fetch-pin.sh" oofs)
CARD=$(sh "$R/ci/fetch-card.sh")
KIT=$(sh "$R/ci/fetch-card.sh" --kit)
PIN=$(head -1 "$R/util/run816/ooe-6502.pin")
OOE=${OOCC_CACHE:-$HOME/.cache/oocc}/ooe-6502-$PIN
B816=$(mktemp -d "${TMPDIR:-/tmp}/oocc-oodos-run816.XXXXXX")
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-oodos.XXXXXX")
trap 'rm -rf "$W" "$B816"' EXIT
[ -f "$OOE/.oocc-built" ] || sh "$R/ci/run816.sh" "$B816" >/dev/null
OUT=${2:-$W/out}
mkdir -p "$OUT"
HOSTCC=${HOSTCC:-gcc}

# The harness, and oofs's tools (its Makefile's sources, built here: the pin's checkout is only read)
cmake -S "$H" -B "$W/harness" -DCMAKE_BUILD_TYPE=Release -Dooe-6502_DIR="$OOE/build" >"$W/harness.log" 2>&1 &&
    cmake --build "$W/harness" >>"$W/harness.log" 2>&1 || { cat "$W/harness.log"; echo "FAIL: the harness"; exit 1; }
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -o "$W/mkfs.oofs" \
    "$OOFS/cmd/mkfs.c" "$OOFS"/lib/*.c "$OOFS"/host/*.c
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -o "$W/fsck.oofs" \
    "$OOFS/cmd/fsck.c" "$OOFS"/lib/*.c "$OOFS"/host/*.c
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -I "$OOFS/cmd" -I "$OOFS/fuse" \
    -o "$W/oofs" "$OOFS/cmd/oofs.c" "$OOFS/cmd/vol.c" "$OOFS/cmd/osg.c" "$OOFS/cmd/bundle.c" "$OOFS/fuse/fmap.c" \
    "$OOFS"/lib/*.c "$OOFS"/host/*.c

# The programs, both ways
"$BIN/cl65" -t oodos -O -o "$W/RUNNER.816" "$H/runner.c"
"$BIN/cl65" -t oodos -O -o "$W/FIRST.816" "$H/first.c"
"$BIN/cl65" -t oodos -O -o "$W/HANG.816" "$H/hang.c"
"$BIN/cl65" -t oodos -O -o "$W/ABORT.816" "$H/abort.c"
"$BIN/cl65" -t oodos -O -o "$W/SHORTOUT.816" "$H/short_stdout.c"
"$BIN/cl65" -t oodos -O -o "$W/STDIOERR.816" "$H/stdio_errors.c"
"$BIN/cl65" -t oodos -O -o "$W/POSIX.816" "$H/posix.c"
"$BIN/cl65" -t oodos -O -o "$W/FILES.816" "$H/files.c"
"$BIN/cl65" -t oodos -O -o "$W/STREAMS.816" "$H/streams.c"
"$BIN/cl65" -t oodos -O -o "$W/DESIG.816" "$H/desig.c"
"$BIN/cl65" -t oodos -O --cc-args --far-rodata -C "$R/src/oodos-tools.cfg" -m "$W/FARRO.map" -o "$W/FARRO.816" \
    "$H/farrodata.c" "$H/farrodata_ext.c"
grep -q '^FARRODATA  *13[0-9A-F]*  *13[0-9A-F]*  *0*[1-9A-F]' "$W/FARRO.map" ||
    { echo "FAIL: FARRO.816's map holds no FARRODATA"; exit 1; }
sh "$R/test/oocc/split.sh" --gen >"$W/split.c"
"$BIN/cl65" -t oodos -O -o "$W/SPLIT.816" "$W/split.c"
"$BIN/cl65" -t oodos -O --code-bank-limit 16384 -o "$W/SPLIT9.816" "$W/split.c"
"$HOSTCC" -std=c99 -D_POSIX_C_SOURCE=200809L -DRUNNER_HOST -O1 -o "$W/host-runner" "$H/runner.c"
mkdir "$W/host"
"$HOSTCC" -std=c99 -D_POSIX_C_SOURCE=200809L -O1 -o "$W/host/FIRST.816" "$H/first.c"
"$HOSTCC" -std=c99 -D_POSIX_C_SOURCE=200809L -O1 -o "$W/host/POSIX.816" "$H/posix.c"
"$HOSTCC" -std=c99 -D_POSIX_C_SOURCE=200809L -O1 -o "$W/host/FILES.816" "$H/files.c"
"$HOSTCC" -std=c99 -D_POSIX_C_SOURCE=200809L -O1 -o "$W/host/STREAMS.816" "$H/streams.c"
"$HOSTCC" -std=c99 -O1 -o "$W/host/DESIG.816" "$H/desig.c"
"$HOSTCC" -std=c99 -O1 -o "$W/host/FARRO.816" "$H/farrodata.c" "$H/farrodata_ext.c"
"$HOSTCC" -std=c99 -O1 -o "$W/host/SPLIT.816" "$W/split.c"
cp "$W/host/SPLIT.816" "$W/host/SPLIT9.816"
# Constructor tables (oocc#116): two modules, a constructor each
"$BIN/cl65" -t oodos -O -o "$W/CONDES.816" "$R/test/oocc/condes/main.c" "$R/test/oocc/condes/other.c"
"$HOSTCC" -std=c99 -O1 -o "$W/host/CONDES.816" "$R/test/oocc/condes/main.c" "$R/test/oocc/condes/other.c"
"$BIN/cl65" -t oodos -O -o "$W/LLPRINT.816" "$R/test/oocc/c/llprintf.c"
"$HOSTCC" -std=c99 -O1 -o "$W/host/LLPRINT.816" "$R/test/oocc/c/llprintf.c"
"$BIN/cl65" -t oodos -O -o "$W/LLSCAN.816" "$R/test/oocc/c/llscan.c"
"$HOSTCC" -std=c99 -O1 -o "$W/host/LLSCAN.816" "$R/test/oocc/c/llscan.c"
"$BIN/cl65" -t oodos -O -o "$W/DIVS.816" "$R/test/oocc/c/divs.c"
"$HOSTCC" -std=c99 -O1 -o "$W/host/DIVS.816" "$R/test/oocc/c/divs.c"
# Objective-C (oocc#118, oocc#186, oocc#187): modules of classes, categories and protocols, and the host's build with
# a runtime in C
O=$R/test/oocc/objc
# (oocc#117: main.c and api.c are built as Objective-C, their sends message expressions)
"$BIN/cl65" -t oodos -O -I "$R/include" --cc-args --objc -o "$W/OBJC.816" "$O/main.c" "$O/sub.m" "$O/api.c" \
    "$O/base.m" "$O/asub.m" "$O/proto.m" "$O/nsobject.m" "$O/refcount.m" "$O/pool.m" "$O/arpool.m" "$O/strings.m" \
    "$O/baseclass.s" "$O/subclass.s"
"$HOSTCC" -std=c99 -O1 -idirafter "$R/include" -o "$W/host/OBJC.816" "$O/main.c" "$O/sub.c" "$O/api.c" "$O/base.c" \
    "$O/asub.c" "$O/proto.c" "$O/nsobject.c" "$O/refcount.c" "$O/pool.c" "$O/arpool.c" "$O/strings.c" \
    "$O/foundation.c" "$O/host.c"
# The lean start's, each with its map
mkdir "$W/LEAN" "$W/host/LEAN"
for f in "$R"/test/oocc/lean/*.c "$H"/lean/*.c; do
    n=$(basename "$f" .c | tr a-z A-Z)
    "$BIN/cl65" -t oodos -O -m "$W/LEAN/$n.map" -o "$W/LEAN/$n.816" "$f"
    "$HOSTCC" -std=c99 -D_POSIX_C_SOURCE=200809L -O1 -o "$W/host/LEAN/$n.816" "$f"
done
# The bank-aligned data segment's program, by oodos.cfg with RODATA aligned to a bank
sed 's/^\(    RODATA: *load = DATA, *type = ro, define = yes\);$/\1, align = $10000;/' "$R/lib/oodos.cfg" >"$W/databank.cfg"
grep -q 'RODATA:.*align = \$10000;$' "$W/databank.cfg" || { echo "FAIL: oodos.cfg's RODATA line changed"; exit 1; }
"$BIN/cl65" -t oodos -O -C "$W/databank.cfg" -o "$W/DATABANK.816" "$H/databank.c"
"$HOSTCC" -std=c99 -O1 -o "$W/host/DATABANK.816" "$H/databank.c"
# The same, every segment bank-aligned
"$BIN/cl65" -t oodos -O --bank-align -o "$W/BANKS.816" "$H/databank.c"
cp "$W/host/DATABANK.816" "$W/host/BANKS.816"
STACK=$(od -An -tu2 -j16 -N2 "$W/FIRST.816" | tr -d ' ')

# The list: what the program is run with, the echo run's input
cat >"$W/LIST.TXT" <<'LIST'
# test/oodos/run.sh: FIRST.816's runs
FIRST.816 args one "two words"  "" x"y z"w end
FIRST.816 files
FIRST.816 heap
FIRST.816 time
FIRST.816 echo
FIRST.816 exit 7
FIRST.816 ret 42
FIRST.816 keys
FIRST.816 tmpfile
FIRST.816 buffer
POSIX.816
FILES.816
STREAMS.816
DESIG.816
FARRO.816
SPLIT.816
SPLIT9.816
CONDES.816
LLPRINT.816
LLSCAN.816
DIVS.816
OBJC.816
LEAN/RET7.816
LEAN/NONL.816
LEAN/EXIT3.816
LEAN/ATEXITONLY.816
LEAN/UNCLOSED.816
LEAN/CAT.816
LEAN/ARGS.816 one "two words" ""
LEAN/CLOCK.816
LEAN/HEAPBANK.816
LEAN/MEMALIGN.816
LEAN/HEAPMAX.816
LEAN/HEAPRAND.816
LEAN/MEMGAP.816
LEAN/HEAPTOP.816
LEAN/GETCMIX.816
LEAN/OWNCLOSE.816
LEAN/WRITEONLY.816
LEAN/READFILE.816
DATABANK.816
BANKS.816
LIST
echo in >"$W/IN.TXT"

# The volume
"$W/mkfs.oofs" -q -s 2048K -b 1024 -n 2048 -L Tests -T 2026-12-04T12:00:00 "$W/TESTS.IMG"
for f in RUNNER.816 FIRST.816 POSIX.816 FILES.816 STREAMS.816 DESIG.816 FARRO.816 SPLIT.816 SPLIT9.816 CONDES.816 LLPRINT.816 LLSCAN.816 DIVS.816 OBJC.816 DATABANK.816 BANKS.816 LIST.TXT; do "$W/oofs" "$W/TESTS.IMG" cp "$W/$f" ":/$f"; done
"$W/oofs" "$W/TESTS.IMG" mkdir :/DIR
"$W/oofs" "$W/TESTS.IMG" cp "$W/IN.TXT" :/DIR/IN.TXT
"$W/oofs" "$W/TESTS.IMG" mkdir :/LEAN
for f in "$W"/LEAN/*.816; do "$W/oofs" "$W/TESTS.IMG" cp "$f" ":/LEAN/$(basename "$f")"; done

# The host's run
cp "$W/LIST.TXT" "$W/host/LIST.TXT"
mkdir "$W/host/DIR"
cp "$W/IN.TXT" "$W/host/DIR/IN.TXT"
(cd "$W/host" && printf 'abc def\n' | ../host-runner LIST.TXT) >"$OUT/host.txt" || true

# OODOS's: the echo run (the fifth) types its line and Ctrl-D; the keys run (the eighth) Backspace, ^Z and Ctrl-D
fail=0
# The lean start's maps: what main(void) returning 7 links, and what argv brings (a module is a map's "LIB(NAME.o):")
for m in fclose heap sys args mainargs; do
    ! grep -q "(${m}\.o):\$" "$W/LEAN/RET7.map" || { echo "FAIL: RET7.816, main(void) returning 7, links $m.o"; fail=1; }
done
for m in args mainargs; do
    grep -q "(${m}\.o):\$" "$W/LEAN/ARGS.map" || { echo "FAIL: ARGS.816, main(argc, argv), doesn't link $m.o"; fail=1; }
done
# The POSIX file calls' maps (oocc#174): a module each, and only what is called linked
! grep -q "(close\.o):\$" "$W/LEAN/OWNCLOSE.map" ||
    { echo "FAIL: OWNCLOSE.816, its own close and the library's remove, links the library's close.o"; fail=1; }
for m in open read lseek close unlink mkdir rmdir; do
    ! grep -q "(${m}\.o):\$" "$W/LEAN/WRITEONLY.map" ||
        { echo "FAIL: WRITEONLY.816, write() alone, links $m.o"; fail=1; }
done
for m in lseek unlink mkdir rmdir remove; do
    ! grep -q "(${m}\.o):\$" "$W/LEAN/READFILE.map" ||
        { echo "FAIL: READFILE.816, open, read, close and write, links $m.o"; fail=1; }
done
for m in open read close; do
    grep -q "(${m}\.o):\$" "$W/LEAN/READFILE.map" ||
        { echo "FAIL: READFILE.816, open, read, close and write, links no $m.o"; fail=1; }
done
# SPLIT.816's and SPLIT9.816's code segments (kind 1), from the header: the count at byte 11, then 16-byte entries
# from byte 32
codesegs () {
    nseg=$(od -An -tu1 -j11 -N1 "$1" | tr -d ' ')
    n=0
    i=0
    while [ "$i" -lt "$nseg" ]; do
        [ "$(od -An -tu1 -j$((32 + 16 * i)) -N1 "$1" | tr -d ' ')" -ne 1 ] || n=$((n + 1))
        i=$((i + 1))
    done
    echo "$n"
}
ncode=$(codesegs "$W/SPLIT.816")
[ "$ncode" -gt 2 ] || { echo "FAIL: SPLIT.816 has $ncode code segments, not its own two or more and the library's"; fail=1; }
ncode9=$(codesegs "$W/SPLIT9.816")
[ "$ncode9" -gt 6 ] ||
    { echo "FAIL: SPLIT9.816 has $ncode9 code segments, not more than CODE to CODE4 and the library's"; fail=1; }
# BANKS.816's segments all bank-aligned (each entry's byte 2, 16)
nseg=$(od -An -tu1 -j11 -N1 "$W/BANKS.816" | tr -d ' ')
i=0
while [ "$i" -lt "$nseg" ]; do
    a=$(od -An -tu1 -j$((32 + 16 * i + 2)) -N1 "$W/BANKS.816" | tr -d ' ')
    [ "$a" -eq 16 ] || { echo "FAIL: BANKS.816's segment $i is aligned to 2^$a, not a bank"; fail=1; }
    i=$((i + 1))
done
"$W/harness/oodosrun" -v "$W/AFTER.IMG" "$OOE/$KIT" "$CARD" "$W/TESTS.IMG" "$STACK" "" "" "" "" 'abc def\r\d' "" "" \
    'ab\bc\r\bq\r\zde\zf\r\d' \
    >"$OUT/com1.txt" 2>"$OUT/stack.txt" || { echo "FAIL: the harness"; fail=1; }
cat "$OUT/stack.txt"
if ! cmp -s "$OUT/host.txt" "$OUT/com1.txt"; then
    echo "FAIL: COM1 isn't the host's:"
    diff "$OUT/host.txt" "$OUT/com1.txt" | head -20
    fail=1
fi
# The volume after the files runs, unmounted and read back (harness.cpp's -v), must be clean to oofs's fsck
if [ ! -s "$W/AFTER.IMG" ]; then
    echo "FAIL: the volume wasn't read back, so fsck.oofs didn't check it"
    fail=1
elif ! "$W/fsck.oofs" -n "$W/AFTER.IMG" >"$OUT/fsck.txt" 2>&1; then
    echo "FAIL: the volume isn't clean:"
    cat "$OUT/fsck.txt"
    fail=1
fi
# The hang check, on a volume of its own with its own limit (-x: 100M cycles, 10 s of the machine's time, to start
# and to end): HANG.816 stop stops the CPU (STP), HANG.816 spin loops, and FIRST.816 after them must still run.
# Each hang must be the harness's exit line, and oodosrun must end (it exits 1, as a run hung): an oodosrun that
# waits for a stopped CPU's cycles never would, so it is given 10 minutes, and a timeout fails.
"$W/mkfs.oofs" -q -s 256K -b 1024 -n 2048 -L Hangs -T 2026-12-04T12:00:00 "$W/HANGS.IMG"
printf 'HANG.816 stop\nHANG.816 spin\nFIRST.816 ret 42\n' >"$W/HANGLIST.TXT"
for f in RUNNER.816 HANG.816 FIRST.816; do "$W/oofs" "$W/HANGS.IMG" cp "$W/$f" ":/$f"; done
"$W/oofs" "$W/HANGS.IMG" cp "$W/HANGLIST.TXT" :/LIST.TXT
hs=0
timeout 600 "$W/harness/oodosrun" -x 100000000 "$OOE/$KIT" "$CARD" "$W/HANGS.IMG" "$STACK" \
    >"$OUT/hang.txt" 2>"$OUT/hang-err.txt" || hs=$?
cat "$OUT/hang-err.txt"
if [ "$hs" -eq 124 ]; then
    echo "FAIL: oodosrun on the hangs didn't end in 10 minutes"
    fail=1
elif [ "$hs" -ne 1 ]; then
    echo "FAIL: oodosrun on the hangs exited $hs, not 1"
    fail=1
fi
hangs=$(grep -c '^exit: a hang, after [0-9]* cycles$' "$OUT/hang.txt" || true)
[ "$hangs" -eq 2 ] || { echo "FAIL: $hangs hangs in its transcript, not 2:"; cat "$OUT/hang.txt"; fail=1; }
grep -q '^hang: stop$' "$OUT/hang.txt" && grep -q '^hang: spin$' "$OUT/hang.txt" ||
    { echo "FAIL: HANG.816 didn't start both times"; fail=1; }
grep -q 'oodosrun: a hang, after [0-9]* cycles (the CPU stopped at [0-9A-F:]*): HANG.816 stop; booting again' \
    "$OUT/hang-err.txt" || { echo "FAIL: the stopped CPU isn't stderr's hang line"; fail=1; }
grep -q '^exit: code 42 how 0$' "$OUT/hang.txt" || { echo "FAIL: FIRST.816 didn't run after the hangs"; fail=1; }

# abort() and SIGABRT's handlers (oocc#196), on a volume of their own: COM1 must be abort.txt
"$W/mkfs.oofs" -q -s 256K -b 1024 -n 2048 -L Aborts -T 2026-12-04T12:00:00 "$W/ABORTS.IMG"
printf 'ABORT.816 none\nABORT.816 returns\nABORT.816 raise\nABORT.816 jump\nABORT.816 raisejump\nABORT.816 again\n' \
    >"$W/ABORTLIST.TXT"
for f in RUNNER.816 ABORT.816; do "$W/oofs" "$W/ABORTS.IMG" cp "$W/$f" ":/$f"; done
"$W/oofs" "$W/ABORTS.IMG" cp "$W/ABORTLIST.TXT" :/LIST.TXT
"$W/harness/oodosrun" "$OOE/$KIT" "$CARD" "$W/ABORTS.IMG" "$STACK" >"$OUT/abort.txt" 2>"$OUT/abort-err.txt" ||
    { cat "$OUT/abort-err.txt"; echo "FAIL: the harness, on ABORT.816"; fail=1; }
if ! cmp -s "$H/abort.txt" "$OUT/abort.txt"; then
    echo "FAIL: ABORT.816's COM1 isn't abort.txt:"
    diff "$H/abort.txt" "$OUT/abort.txt" | head -20
    fail=1
fi

# test_short_stdout (oocc#200): stdout redirected to a file on a nearly full volume, on a volume of its own (filled
# by the program): COM1 must be short_stdout.txt
"$W/mkfs.oofs" -q -s 256K -b 1024 -n 2048 -L Short -T 2026-12-04T12:00:00 "$W/SHORT.IMG"
printf 'SHORTOUT.816\n' >"$W/SHORTLIST.TXT"
for f in RUNNER.816 SHORTOUT.816; do "$W/oofs" "$W/SHORT.IMG" cp "$W/$f" ":/$f"; done
"$W/oofs" "$W/SHORT.IMG" cp "$W/SHORTLIST.TXT" :/LIST.TXT
"$W/harness/oodosrun" "$OOE/$KIT" "$CARD" "$W/SHORT.IMG" "$STACK" >"$OUT/short.txt" 2>"$OUT/short-err.txt" ||
    { cat "$OUT/short-err.txt"; echo "FAIL: the harness, on SHORTOUT.816"; fail=1; }
if ! cmp -s "$H/short_stdout.txt" "$OUT/short.txt"; then
    echo "FAIL: test_short_stdout: SHORTOUT.816's COM1 isn't short_stdout.txt:"
    diff "$H/short_stdout.txt" "$OUT/short.txt" | head -20
    fail=1
fi

# test_stdio_fwrite_lbf_short_flush, test_stdio_vfprintf_failed_flush, test_stdio_clearerr_after_failed_flush and
# test_stdio_fclose_failed_flush (oocc#225): stdio's error paths, on a volume of their own (filled by the program): COM1 must be stdio_errors.txt
"$W/mkfs.oofs" -q -s 256K -b 1024 -n 2048 -L Errors -T 2026-12-04T12:00:00 "$W/ERRORS.IMG"
printf 'STDIOERR.816\n' >"$W/ERRLIST.TXT"
for f in RUNNER.816 STDIOERR.816; do "$W/oofs" "$W/ERRORS.IMG" cp "$W/$f" ":/$f"; done
"$W/oofs" "$W/ERRORS.IMG" cp "$W/ERRLIST.TXT" :/LIST.TXT
"$W/harness/oodosrun" "$OOE/$KIT" "$CARD" "$W/ERRORS.IMG" "$STACK" >"$OUT/stdioerr.txt" 2>"$OUT/stdioerr-err.txt" ||
    { cat "$OUT/stdioerr-err.txt"; echo "FAIL: the harness, on STDIOERR.816"; fail=1; }
if ! cmp -s "$H/stdio_errors.txt" "$OUT/stdioerr.txt"; then
    echo "FAIL: stdio's error paths: STDIOERR.816's COM1 isn't stdio_errors.txt:"
    diff "$H/stdio_errors.txt" "$OUT/stdioerr.txt" | head -20
    fail=1
fi

# Every line of LIST.TXT run and ended (an exit line ends a line: it starts one unless the program's output had no
# newline at its end)
listed=$(grep -c '^[^#]' "$W/LIST.TXT")
runs=$(grep -c 'exit: code [0-9]* how [0-9]*$' "$OUT/com1.txt" || true)
[ "$runs" -eq "$listed" ] || { echo "FAIL: $runs runs ended, not LIST.TXT's $listed"; fail=1; }
# Each run's start found (its stack line): a start the harness misses is run with no stack watch, and a false one
# fills a stack that isn't the program's (on OODOS 2.3 and later the start check looked for the command line in
# bank 0, found no start, and filled the runner's stack and guard instead)
starts=$(grep -c '^stack: [0-9]* bytes of [0-9]*: ' "$OUT/stack.txt" || true)
[ "$starts" -eq "$listed" ] || { echo "FAIL: $starts runs' starts found, not LIST.TXT's $listed"; fail=1; }
rm -rf "$W"
if [ "$fail" -eq 0 ]; then echo "OODOS programs: $runs runs, COM1 the host's; SPLIT.816 $ncode code segments, SPLIT9.816 $ncode9; $hangs hangs reported and gone on from; ABORT.816 abort.txt; SHORTOUT.816 short_stdout.txt; STDIOERR.816 stdio_errors.txt"; else echo "OODOS programs: FAILED"; fi
[ "$fail" -eq 0 ]

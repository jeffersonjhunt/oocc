#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc's native 65816 tests: each test/oocc/c/*.c is compiled with cc65, assembled, linked with
# the native library (lib/oocc-medium.lib: crt0, the runtime and the C library), and with the assembly source of the
# same name beside it if there is one, and run in run816, in a work folder
# of its own (files it writes go there) with the words of its "args: ..." comment, if it has one, after the image
# and stdin from /dev/null; its exit code must be the one its "expect: N" comment gives. It has 10,000,000 cycles,
# or the number its "cycles: N" comment gives (C4(c): qsortbig.c).
# run816 turns a crash into 255 and a hang into 254; a function that leaves the stack unbalanced does one or the
# other, since its RTL returns somewhere else.
# DeadScratch's table of what each runtime helper reads must name rt816.s's and rt816ll.s's helpers, and each helper's result must
# not change with the bytes of r0-r3 outside its entry (oocc#8, F4).
# Under -O, c/signloop.c's signed loops must have no PHA with a PLA straight after it (oocc#8, F3).
# Under -O, c/modmask.c's unsigned remainders by a power of two must call no remainder helper (oocc#54, ModMask).
# Under -O, c/knownbranch.c's branched() must have no "lda #$0000" or "lda #$0001" with a beq or bne straight after it
# (oocc#99, KnownBranch).
# Under -O in LARGE, c/deadbank.c's line() must have no "lda rN+2 / tax / lda [rN]" before its first call (oocc#99,
# DeadBank).
# Under -O in LARGE, c/farptrarg.c's getindex() must have no PHX, PHA or n,s load: its pointer used from A and X
# (oocc#101, FarPointer).
# Under -O in LARGE, c/farword.c's low() and lowat() must have no "lda [rN],y" straight before another load through
# rN, "lda [rN]" or "ldy #n / lda [rN],y": a far long's high word loaded and not used (oocc#148, UnusedWrites); and
# its vlow(), the same read of a volatile long, must keep "lda [rN],y" straight before "lda [rN]".
# Under -O, c/deadload.c's mlow(), fhigh(), mlowat() and fhighat() must read their long through the pointer once, its
# other half's load dropped (MEDIUM's "ldx a:$n+2,y" before "lda a:$n,y", a far pointer's "lda [rN]" after "lda
# [rN],y / tax"), and vmlow() and vfhigh(), the same of a volatile long, twice (oocc#152, UnusedWrites); so must
# mhigh(), MEDIUM's "lda a:$n,y" after "ldx a:$n+2,y" dropped, and vmhigh(), its volatile long's, twice (oocc#156).
# Under -O, c/farstep.c's step() and back(), a far pointer stepped in place through a far pointer as a statement, must
# load nothing through the pointer after the step's store, its high word unused; used(), whose value is returned,
# and vstep() and vback(), the pointer volatile (vback()'s a volatile struct's member), must load it once (oocc#164,
# UnusedWrites).
# c/volcast.c's volatile long read through a cast to int or char, and volatile int through a cast to char, must load
# every byte: two loads through the pointer for the long, one for the int, in every model, plain and -O (oocc#151).
# c/bool.c's storeb(), a comparison stored into a bool, must be storec()'s code, the same stored into an unsigned char,
# without its "and #$00FF", in every model, plain and -O; and a _Bool must be refused by --standard c89 and taken by
# c99 and the default, and <stdbool.h>'s bool compile in all three (oocc#176).
# c/desig.c and c/complit.c (oocc#122: designated initializers and compound literals) run again compiled with
# --standard c99; the host's gcc -std=c99 build of each must exit 0 too, so that their values are C's; and of
# c/cliteral_recursive.c and c/cliteral_far.c (oocc#213: a block-scope compound literal's object, one for each call;
# its computed elements' stores past 255 bytes and inside a variadic call's frame).
# test/oocc/err/desig.c must be refused, an error on each line it marks (a designator naming no element or member, a
# file-scope compound literal not constant, an array of unknown size too large); test/oocc/err/desigc89.c must be
# refused under --standard c89 on each line it marks, and compile with no message under c99 and the default; and
# test/oocc/err/initfloat.c, a floating-point initializer, must stop with its fatal error on the line it marks
# (oocc#122).
# Under -O, c/loopkind.c's counted() must keep a word in r4-r7 (oocc#101, PromoteSlots by the kind of loop).
# Under -O, c/dupext.c's isnl() and isminus() must have no "and #$00FF" or signed char extension twice in a row
# (oocc#99, DupExt).
# Under -O, c/inline.c's tiny() must call nothing, its accessor geta() inlined, and geta() must not be output
# (oocc#126, Inline).
# Under -O, c/unroll.c's twice() must call mark() twice, its counted loop's body made twice at -O2 (#pragma optimize),
# and once(), the same loop with a break, once (oocc#127, Unroll).
# Under -O, c/unroll.c's halve() must halve its while (n--) count in place, twice (the counter its test decrements
# loaded, shifted right and stored back), its body never naming n, and whiledown(), whose body reads n, must not
# (oocc#127, Unroll).
# test/oocc/abi/calls.s, the convention's call sequences by hand, must exit 42 too.
# test/oocc/asm/emptydef.s, ca65's `.define X ()' (plans/o816-layouts.md, answer 4), must assemble to cc65 2.19's
# bytes, beside a `.define' with parameters, one without a list and a classic `.macro', unchanged.
# test/oocc/err/c99goto.c must compile, warning on the lines it marks (a goto past a C99 declaration's initialisation).
# test/oocc/err/fpcast.c must fail to compile, with its errors on the lines it marks; test/oocc/err/fpint.c must
# compile, with its warnings on the lines it marks; test/oocc/err/bigfunc.c must be refused, a function larger than
# the code bank limit (the code split), on the line it marks. test/oocc/err/structrv.c must be refused, an error on
# each line it marks (a member of a struct rvalue stored to); test/oocc/err/structrvok.c, read, must compile; so must
# test/oocc/err/rvaddr.c and rvaddrok.c (what isn't an lvalue: H4-H6). test/oocc/err/unusedset.c must warn each
# variable it marks set but never read, and unusedsetok.c none (plans/unused-warn.md). test/oocc/err/regaddr.c must be
# refused on each line it marks: the address of a register object (plans/clean-fork.md, unit 3's review U3R-3).
# test/oocc/err/structcopy.c must be refused on each line it marks, a struct copied from a value that is no struct,
# with no internal error (oocc#244).
# test/oocc/err/port32.c must warn on each line it marks, and port32ok.c on none (oocc#120, -W +port32).
# test/oocc/err/port32byte.c must warn on each line it marks, and port32byteok.c on none (oocc#175: a wider value into
# a one-byte enum), and neither with --int-enums.
# test/oocc/err/port32ll.c must warn on each line it marks and on none of its others (oocc#211, long long).
# c/intenums.c runs again compiled with --int-enums -DINT_ENUMS, and built so by cl65, every enum type int (oocc#173);
# so does c/negenums.c, negative enum constants followed by implied ones (oocc#180), but not through cl65; and
# c/llconst.c under --standard c99 -DSTD_C99 (oocc#123), its unsuffixed decimals over 2^31 - 1 long long;
# test/oocc/err/intenums.c must warn under --int-enums on each line it marks, an enum that can't be int, and on none
# without it or with -W -int-enums.
# test/oocc/err/llerr.c must be refused on each line it marks, and test/oocc/err/llwarn.c compile under --standard
# c89, warning on each line it marks (oocc#123, long long).
# test/oocc/err/farerr.c must be refused in MEDIUM on each line it marks (a far pointer made near without a cast, and
# __far on an object), and test/oocc/err/farwarn.c compile there, warning on each line it marks (a far pointer cast
# to a near one or a narrow integer): spec/abi-65816.md 9.10.
# test/oocc/c/llprintf.c's and llscan.c's output must be the host gcc build's, byte for byte; test/oocc/c/noll.c's map
# must name no 64-bit module, and with -DLLVALUE or -DLLPOINTER printf's or scanf's 64-bit conversions, as with
# -DLLVFORMAT or -DLLVOIDPTR, a literal format's ll and no long long's type passed; and
# test/oocc/err/llfmt.c compile, warning on each line it marks (oocc#216, long long's library); so must
# test/oocc/err/hhfmt.c (oocc#219, hh given a char, a short or an int), and test/oocc/err/nfmt.c (oocc#233, %n's
# pointer by its size). Each header in
# include/ and include/sys/, included alone, must compile under --standard c89 --warnings-as-errors: no C89 long long
# warning from a system header (oocc#216, review R216-1).
# test/oocc/c/divs.c's output (div, ldiv and lldiv) must be the host gcc build's too, and noll.c's maps must name no
# div module, since none of them calls one (oocc#210).
# The lean start's exit and flush cases (plans/lean-start.md), test/oocc/lean/*.c: each is run as above, and what it
# writes to stdout must be its NAME.out exactly; unclosed.c's file, never closed, must hold what it wrote.
# Constructor tables (oocc#116), test/oocc/condes/: main.c and other.c, each with a constructor, other.c's compiled into
# CODE2 (another bank), with early.s (a constructor of priority 20) and data2.s, linked by the model's config with a
# far data table added (CONDES type 3, 4-byte entries), must exit 0, and say what the host's build of main.c and
# other.c (gcc's constructors) says.
# Objective-C (oocc#117, oocc#118, oocc#183, oocc#184, oocc#186, oocc#187, oocc#247), test/oocc/objc/: main.c and api.c
# (the runtime's object API), with base.m, asub.m and sub.m (six classes and two categories from source, a +load in four
# of them, and instance variables in two) and proto.m (protocols, conformance through them, a send typed by one, and
# @protocol (P) in a static and a file-scope initializer), their
# records the front end's (the classes', the categories', and each module's own copies of the protocols', constant in
# OBJC_CLASS and OBJC_CONST, across four modules), and baseclass.s and subclass.s (the classes' far addresses), linked
# by the model's config, must exit 0, and say what the host's build of main.c and api.c with base.c, asub.c, sub.c and
# proto.c (the methods in C, and proto.m's records) and host.c (the other records and a runtime in C) says; abort.c,
# linked with them (main.c without its main()), must end by abort(), exit 1, its output the runtime's line "objc: Base
# doesn't respond to twice:" (a method Base lacks, with no doesNotRecognizeSelector:); and records.c, linked with them
# and oldrecords.s, must exit 0: the front end's records of the classes, the categories and the protocols are the
# ones written by hand before it, field by field (objc/records_match). oocc#117: main.c, api.c and abort.c are built
# as Objective-C (--objc), each send a message expression (super, a struct result, a variadic method, nil, class
# methods), and the host's build compiles them as C, each send a call to host.c's messenger. oocc#188: with
# nsobject.m, refcount.m and pool.m too, NSObject's methods, the counts of owners and the autorelease pools on the
# library's NSObject and NSAutoreleasePool (objects freed, and the heap back where it was), against the host's
# nsobject.c, refcount.c and pool.c, and foundation.c, the two classes in C. oocc#248: with arpool.m too,
# @autoreleasepool blocks, each way out draining its pool (the object autoreleased in it freed, the pools open back to
# those before), against arpool.c, each drain written out. oocc#189: with strings.m too, NSString, NSMutableString and
# @"..." literals (objc/strings, objc/string_equal_hash, objc/mutable_append, objc/string_heap, objc/literal_record,
# objc/literal_shared, objc/description; oocc#267: objc/literal_modules, a literal of nsobject.m's too), against
# strings.c, each value worked out by the C library.
# test/oodos/abort.c (oocc#196) must end with 1 for abort() with no handler and with a handler that returns, 5 for
# raise() with a handler that returns, 6 and 7 for a handler left by longjmp from abort() and raise(), and 1 for a
# second abort() after the jump (the handler reset to SIG_DFL).
# cl65 builds ret42.c for run816 in one line, its config and library named alone (found in cfg/ and lib/ beside
# bin/) and the model by --model, and it must exit 42 (plans/clean-fork.md, unit 5's answers 3 and 4).
# The model options (spec/abi-65816.md 9.1): cc65 -t oodos with --model medium, in either order, must stop at once,
# saying -t oodos is LARGE (it compiled MEDIUM, and the link then failed: plans/cleanup-after-1.0.md, item 4);
# --model small (SMALL isn't built yet) and a model that isn't one must be refused too, writing nothing. With no option
# the model is MEDIUM, with -t oodos LARGE: each imports its marker and defines its macro (__OOCC_MEDIUM__,
# __OOCC_LARGE__), as --model medium and large do; cl65 passes --model to the compiler. oocc 1.0's --data-model,
# removed in 1.6, must be refused by cc65 and cl65 alike, writing nothing, the error naming the --model to use.
# --opt-off (oocc#128): inline.c at -O with cc65 --opt-off=Inline, --opt-off Inline and cl65's two forms must give
# what OOCC_OPT_OFF=Inline gives, which must differ from -O's with every step on.
# cc65, ca65 and ld65 started by a bare name (argv[0] with no '/') that PATH doesn't find must still build ret42.c:
# each looks for its own folder on PATH, and looped for ever when no folder held it (src/common/searchpath.c,
# SearchPathBin). python3 starts them so, PATH an empty folder, each given 60 seconds.
# Objective-C sources (oocc#185): test/oocc/objc/plain_m.m, plain C, built by cl65, must print and exit what it does
# copied to a .c file; objc/import_once.m, a header #imported twice and #included after, one #included then
# #imported, and one #imported by two spellings of its path, must compile in Objective-C and copied to a .c file in C,
# each header read once; objc/objc_macro.m must find __OBJC__ 1, copied to a .c file
# not defined, and that .c file with --objc 1; and test/oocc/err/objc_at.m must be refused, one error on each line it
# marks (each '@' construct not built yet). oocc#186: test/oocc/err/objc_class.m must be refused, one error on each line
# it marks (a class declared or implemented twice, a superclass with no @interface, a method with no declaration or
# with other types, a C declaration in a class's body, an @interface in a function, oocc#188: instance variables in an
# @implementation, braces inside them, skipped whole), one warning on each it marks WARN.
# oocc#117: objc/send_order.m, send_id.m, selector_expr.m and init_bracket.m, message expressions, must each exit 0;
# test/oocc/err/objc_send.m must be refused, one error on each line it marks ERR and one warning on each it marks WARN.
# oocc#187: test/oocc/err/objc_proto.m too, for protocols and categories.
# oocc#189: test/oocc/err/objc_string.m must be refused, one error on each line it marks, saying why (an @"..." with no
# NSString's @interface seen, a wide @L"...").
# oocc#248: test/oocc/err/arpool-into.m must be refused, one error on each line it marks (a jump into an
# @autoreleasepool block, by a goto or a case or default label; @autoreleasepool with no block).
# oocc#249: test/oocc/err/instancetype-send.m must compile, warning on each line it marks (a send checked through an
# instancetype result, or a ?: of two unrelated classes), test/oocc/err/instancetype-compiles.m compile with no
# message (what instancetype's results and ?: of object pointers must still do), and test/oocc/err/instancetype-place.m
# be refused on each line it marks (instancetype outside a result).
# The checks that depend on neither the model nor -O (calls.s, HelperReads's names, emptydef.s, err/'s files, the
# model options, --opt-off, the bare names) run once, in MEDIUM without OOCC_OPT; the others in every model, plain
# and -O.
#
# Usage: test/oocc/run.sh RUN816 BINDIR
# OOCC_OPT: options given to every native compile here, "-O" for the optimizer's run (C3(c), plans/c3-optimiser.md
# answer 2); empty, the compiler's own code.
set -e
# OOCC_MODEL: the model (C4(c), spec/abi-65816.md section 9): medium, the default (compiled with no option), or
# large, which compiles with --model large and links lib/oocc-large.lib by run816-large.cfg
case ${OOCC_MODEL:-medium} in
    medium) MODEL= ; LIBNAME=oocc-medium ; CFGNAME=run816 ;;
    large) MODEL="--model large" ; LIBNAME=oocc-large ; CFGNAME=run816-large ;;
    *) echo "$0: OOCC_MODEL is medium or large, not '$OOCC_MODEL'" >&2; exit 2 ;;
esac
[ $# -eq 2 ] || { echo "usage: $0 RUN816 BINDIR" >&2; exit 2; }
RUN816=$1
BIN=$2
H=$(cd "$(dirname "$0")" && pwd)
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-native.XXXXXX")
L=$H/../../lib
INC="-I $H/../../include"
[ -f "$L/$LIBNAME.lib" ] && [ -f "$L/$CFGNAME.cfg" ] ||
    { echo "no lib/$LIBNAME.lib: build it with make lib" >&2; exit 2; }

# one FILE EXPECT [ARG...]: 0 if FILE built and, given the ARGs, exited EXPECT; ONE_OPTS, the compiler's options more
ONE_OPTS=
one() {
    n=$(basename "$1")
    n=${n%.[cm]}
    # shellcheck disable=SC2086 # ONE_OPTS is words
    "$BIN/cc65" $MODEL $OOCC_OPT $ONE_OPTS $INC -W -unused-param -o "$W/$n.s" "$1" &&
    "$BIN/ca65" -o "$W/$n.o" "$W/$n.s" || return 1
    objs="$W/$n.o"
    if [ -f "${1%.[cm]}.s" ]; then
        "$BIN/ca65" -o "$W/$n-s.o" "${1%.[cm]}.s" || return 1
        objs="$objs $W/$n-s.o"
    fi
    # shellcheck disable=SC2086 # objs is words
    "$BIN/ld65" -C "$L/$CFGNAME.cfg" -o "$W/$n.bin" $objs "$L/$LIBNAME.lib" || return 1
    e=$2
    shift 2
    set +e
    mkdir -p "$W/run.$n"
    (cd "$W/run.$n" && "$RUN816" -x "$CYCLES" "../$n.bin" "$@" <"/dev/null" >"../$n.out" 2>&1)
    rc=$?
    set -e
    [ "$rc" -eq "$e" ] || { echo "$n: exit $rc, expected $e $(cat "$W/$n.out")"; return 1; }
}

pass=0
fail=0
# oocc#8, F4: DeadScratch's table of the bytes of r0-r3 each runtime helper reads (HelperReads, src/cc65/codeopt.c)
# against libsrc/rt816.s: its names must be the helpers rt816.s exports, and each helper, called with the bytes its
# entry gives set to its operand and every other byte of r0-r3 filled with $5A, then with $A5, must return the same A
# and X, and the same rq (oocc#123: the 64-bit helpers' result, rq set to 3 before each call), both times (a byte
# read outside the entry changes the result: a divisor's or multiplier's high word, or __callr0's return address on
# the stack)
table=$(sed -n '/^} HelperReads\[\] = {$/,/^};$/s/^ *{ "\([A-Za-z0-9_]*\)", *0x\([0-9A-Fa-f]*\) },$/\1 \2/p' \
    "$H/../../src/cc65/codeopt.c")
echo "$table" | while read -r name mask; do
    {
        printf '\t.setcpu "65816"\n\t.smart on\n\t.a16\n\t.i16\n\t.autoimport on\n'
        printf '\t.forceimport __oocc_model_%s\n\t.forceimport __STARTUP__\n' "${OOCC_MODEL:-medium}"
        printf '\t.export __oocc_main := _main\n\t.export _main\n\t.segment "CODE"\n_main:\n'
        for fill in '$5A5A' '$A5A5'; do
            printf '\tlda #%s\n' "$fill"
            for b in 0 2 4 6 8 10 12 14; do printf '\tsta $%02X\n' "$b"; done
            printf '\tsep #$20\n'
            b=0
            while [ "$b" -lt 16 ]; do
                if [ $(((0x$mask >> b) & 1)) -eq 1 ]; then
                    case $name:$b in
                        __callr0:0) v='<target' ;;
                        __callr0:1) v='>target' ;;
                        __callr0:2) v='^target' ;;
                        *:0) v='$07' ;;
                        *:2) v='$03' ;;
                        *) v='$00' ;;
                    esac
                    printf '\tlda #%s\n\tsta $%02X\n' "$v" "$b"
                fi
                b=$((b + 1))
            done
            printf '\trep #$20\n\tlda #$0003\n\tsta $22\n\tstz $24\n\tstz $26\n\tstz $28\n'
            printf '\tlda #$7654\n\tldx #$8765\n\tjsl f:%s\n\tpha\n\tphx\n' "$name"
            printf '\tlda $22\n\tpha\n\tlda $24\n\tpha\n\tlda $26\n\tpha\n\tlda $28\n\tpha\n'
        done
        printf '\tldy #42\n'
        for k in 0 2 4 6 8 10; do printf '\tlda %d,s\n\tcmp %d,s\n\tbne bad\n' $((13 + k)) $((1 + k)); done
        printf '\tbra good\nbad:\tldy #1\n'
        printf 'good:\ttsc\n\tclc\n\tadc #24\n\ttcs\n\ttya\n\trtl\ntarget:\trtl\n'
    } >"$W/helper.s"
    if ! "$BIN/ca65" -o "$W/helper.o" "$W/helper.s" ||
       ! "$BIN/ld65" -C "$L/$CFGNAME.cfg" -o "$W/helper.bin" "$W/helper.o" "$L/$LIBNAME.lib"; then
        echo "HelperReads $name: didn't build"
        echo fail >>"$W/helper.fail"
        continue
    fi
    set +e
    "$RUN816" -x 1000000 "$W/helper.bin" >/dev/null 2>&1
    rc=$?
    set -e
    if [ "$rc" -ne 42 ]; then
        echo "HelperReads $name: reads a byte of r0-r3 outside \$$mask (exit $rc)"
        echo fail >>"$W/helper.fail"
    fi
done
if [ -f "$W/helper.fail" ]; then
    fail=$((fail + 1))
else
    pass=$((pass + 1))
fi
for t in "$H"/c/*.c; do
    expect=$(sed -n 's/.*expect: \([0-9][0-9]*\).*/\1/p' "$t" | head -1)
    CYCLES=$(sed -n 's/.*cycles: \([0-9][0-9]*\).*/\1/p' "$t" | head -1)
    CYCLES=${CYCLES:-10000000}
    if [ -z "$expect" ]; then
        echo "$(basename "$t"): no 'expect: N' comment"
        fail=$((fail + 1))
    # the args, split into words but not matched as file names
    # shellcheck disable=SC2086 # split on purpose
    elif args=$(sed -n 's/.*args: \(.*\) \*\/.*/\1/p' "$t" | head -1) && set -f && set -- $args && set +f &&
        one "$t" "$expect" "$@"; then
        pass=$((pass + 1))
    else
        fail=$((fail + 1))
    fi
done
# oocc#173: c/intenums.c again under --int-enums, every enum type int, and oocc#180's c/negenums.c, negative enum
# constants followed by implied ones, each from a folder of its own (its name its own)
mkdir -p "$W/intenums"
CYCLES=10000000
ONE_OPTS="--int-enums -DINT_ENUMS"
for n in intenums negenums; do
    cp "$H/c/$n.c" "$W/intenums/$n-int.c"
    if one "$W/intenums/$n-int.c" 0; then
        pass=$((pass + 1))
    else
        echo "c/$n.c, --int-enums: failed (above)"
        fail=$((fail + 1))
    fi
done
# oocc#123 (code review CR-3): c/llconst.c again under --standard c99, its unsuffixed decimals from 2^31 to 2^32 - 1
# long long (decision 13)
cp "$H/c/llconst.c" "$W/intenums/llconst-c99.c"
ONE_OPTS="--standard c99 -DSTD_C99"
if one "$W/intenums/llconst-c99.c" 42; then
    pass=$((pass + 1))
else
    echo "c/llconst.c, --standard c99: failed (above)"
    fail=$((fail + 1))
fi
# oocc#122: c/desig.c and c/complit.c again under --standard c99, which takes them as the default does
mkdir -p "$W/c99"
ONE_OPTS="--standard c99"
for n in desig complit; do
    cp "$H/c/$n.c" "$W/c99/$n-c99.c"
    if one "$W/c99/$n-c99.c" 0; then
        pass=$((pass + 1))
    else
        echo "c/$n.c, --standard c99: failed (above)"
        fail=$((fail + 1))
    fi
done
ONE_OPTS=
# oocc#216: c/llprintf.c's and c/llscan.c's output (printf's and scanf's 64-bit conversions, strtoll's and the rest),
# run above, must be what the same program built by the host's gcc says, byte for byte; and c/divs.c's (oocc#210:
# div, ldiv and lldiv, a wrong rounding or a wrong struct return)
for n in llprintf llscan divs; do
    if ! "${HOSTCC:-gcc}" -std=c99 -O1 -o "$W/$n-host" "$H/c/$n.c" >"$W/$n-host.log" 2>&1; then
        echo "c/$n.c: the host's gcc didn't build it: $(grep -m1 error "$W/$n-host.log")"
        fail=$((fail + 1))
    elif ! "$W/$n-host" >"$W/$n-host.out" 2>&1; then
        echo "c/$n.c: the host's build exited $?, so its output can't be trusted"
        fail=$((fail + 1))
    elif cmp -s "$W/$n-host.out" "$W/$n.out"; then
        pass=$((pass + 1))
    else
        echo "c/$n.c: its output isn't the host's:"
        diff "$W/$n-host.out" "$W/$n.out" | head -6
        fail=$((fail + 1))
    fi
done
# oocc#216 (design D5): c/noll.c, printf, scanf and strtol in 32 bits and no long long, linked with a map, must link no
# 64-bit module; built with -DLLVALUE (a long long passed to printf) its map must name printf's 64-bit conversions,
# and with -DLLPOINTER (a pointer to one passed to sscanf) scanf's: the compiler's import, both ways; with -DLLVOIDPTR
# (the pointer passed as a void *) scanf's and -DLLVFORMAT ("%lld" given to a printf-like function of a va_list)
# printf's, by the literal format's ll (review R216-2)
LL64="_OOCLIB_print_ll _OOCLIB_scan_ll _OOCLIB_strtox_ll printll scanll rt816ll strtoll strtoull atoll llabs lldiv
imaxabs imaxdiv strtoimax strtoumax"
for v in none LLVALUE LLPOINTER LLVOIDPTR LLVFORMAT; do
    d=; [ "$v" = none ] || d=-D$v
    # shellcheck disable=SC2086 # options are words
    if ! { "$BIN/cc65" $MODEL $OOCC_OPT $INC $d -o "$W/noll-$v.s" "$H/c/noll.c" &&
           "$BIN/ca65" -o "$W/noll-$v.o" "$W/noll-$v.s" &&
           "$BIN/ld65" -C "$L/$CFGNAME.cfg" -m "$W/noll-$v.map" -o "$W/noll-$v.bin" "$W/noll-$v.o" "$L/$LIBNAME.lib"
         } >"$W/noll-$v.log" 2>&1; then
        echo "c/noll.c ($v): didn't build: $(grep -i -m1 error "$W/noll-$v.log")"
        fail=$((fail + 1))
        continue
    fi
    bad=
    mods=" $(sed -n 's/^.*lib(\(.*\)\.o):$/\1/p' "$W/noll-$v.map" | tr '\n' ' ') "
    # oocc#210 (review R210-3): none of them calls div or ldiv, so their maps hold neither module; this fails if a
    # library module they link, such as printf's integer printing, starts to call div or ldiv, a cost to every program
    for m in div ldiv; do
        case "$mods" in *" $m "*) bad="$bad $m" ;; esac
    done
    case $v in
        none) want= ;;
        LLVALUE) want="_OOCLIB_print_ll printll" ;;
        LLPOINTER | LLVOIDPTR) want="_OOCLIB_scan_ll scanll" ;;
        LLVFORMAT) want="_OOCLIB_print_ll printll" ;;
    esac
    for m in $LL64; do
        case "$mods" in
            *" $m "*) case " $want " in *" $m "*) ;; *) [ "$m" = rt816ll ] && [ -n "$want" ] || bad="$bad $m" ;; esac ;;
            *) case " $want " in *" $m "*) bad="$bad no-$m" ;; esac ;;
        esac
    done
    if [ -z "$bad" ]; then
        pass=$((pass + 1))
    else
        echo "c/noll.c ($v): its map is wrong:$bad (no-NAME: a module it should link and doesn't)"
        fail=$((fail + 1))
    fi
done
if [ $((pass + fail)) -eq 0 ]; then
    echo "FAIL: no native tests found in $H/c"
    rm -rf "$W"
    exit 1
fi
# oocc#8, F3: under -O, signloop.c's loops (their compare built as it was) have no PHA with a PLA straight after it
case " $OOCC_OPT " in
    *" -O "*)
        got=$(awk '/^\.proc\t_/ { p = $2 } /^\.endproc/ { p = "" }
                   p != "" && prev ~ /^\tpha$/ && $0 ~ /^\tpla$/ { print p } { prev = $0 }' "$W/signloop.s" | tr '\n' ' ')
        if [ -f "$W/signloop.s" ] && [ -z "$got" ]; then
            pass=$((pass + 1))
        else
            echo "c/signloop.c, -O: a PHA and PLA left together in ${got:-(no signloop.s)}"
            fail=$((fail + 1))
        fi
        # oocc#54, ModMask: modmask.c's unsigned remainders by 2^k are masks, with no remainder helper called
        if [ -f "$W/modmask.s" ] && ! awk '/^\.proc\t_applied/ { p = 1 } /^\.endproc/ { p = 0 }
                p && /n816_[us]mod/ { found = 1 } END { exit !found }' "$W/modmask.s" &&
            grep -q '^\.proc.*_applied' "$W/modmask.s"; then
            pass=$((pass + 1))
        else
            echo "c/modmask.c, -O: applied() calls a remainder helper (or no modmask.s)"
            fail=$((fail + 1))
        fi
        # oocc#99, KnownBranch: branched()'s && made into 0 or 1 is no longer branched on
        if [ -f "$W/knownbranch.s" ] && grep -q '^\.proc.*_branched' "$W/knownbranch.s" &&
            ! awk '/^\.proc\t_branched/ { p = 1 } /^\.endproc/ { p = 0 } /\.dbg/ { next }
                p && prev ~ /lda[ \t]+#\$000[01]$/ && $0 ~ /^\t[bj](eq|ne)[ \t]/ { found = 1 }
                p { prev = $0 } END { exit !found }' "$W/knownbranch.s"; then
            pass=$((pass + 1))
        else
            echo "c/knownbranch.c, -O: branched() branches on a 0 or 1 just loaded (or no knownbranch.s)"
            fail=$((fail + 1))
        fi
        # oocc#99, DeadBank: line()'s first loop loads no bank into X it doesn't use (LARGE: MEDIUM has no bank)
        if [ "${OOCC_MODEL:-medium}" = large ]; then
            if [ -f "$W/deadbank.s" ] && grep -q '^\.proc.*_line' "$W/deadbank.s" &&
                ! awk '/^\.proc\t_line/ { p = 1 } /^\.endproc/ || /jsl/ { p = 0 } /\.dbg/ { next }
                    p && p2 ~ /lda[ \t]+r[0-7]\+2$/ && p1 ~ /^\ttax$/ && $0 ~ /lda[ \t]+\[r[0-7]\]/ { found = 1 }
                    { p2 = p1; p1 = $0 } END { exit !found }' "$W/deadbank.s"; then
                pass=$((pass + 1))
            else
                echo "c/deadbank.c, -O: line() loads a bank into X it doesn't use before its call (or no deadbank.s)"
                fail=$((fail + 1))
            fi
            # oocc#101, FarPointer: getindex() uses its pointer from A and X, with no push of it read back
            if [ -f "$W/farptrarg.s" ] && grep -q '^\.proc.*_getindex' "$W/farptrarg.s" &&
                ! awk '/^\.proc\t_getindex/ { p = 1 } /^\.endproc/ { p = 0 }
                    p && /^\t(phx|pha|lda[ \t]+[0-9]+,s)/ { found = 1 } END { exit !found }' "$W/farptrarg.s"; then
                pass=$((pass + 1))
            else
                echo "c/farptrarg.c, -O: getindex() pushes its pointer and reads it back (or no farptrarg.s)"
                fail=$((fail + 1))
            fi
            # oocc#148, UnusedWrites: low() and lowat() load no far long's high word they replace straight after
            if [ -f "$W/farword.s" ] && grep -q '^\.proc.*_lowat' "$W/farword.s" &&
                ! awk '/^\.proc\t_low(at)?:/ { p = 1 } /^\.endproc/ { p = 0 } /\.dbg/ { next }
                    p && prev ~ /lda[ \t]+\[r[0-7]\],y$/ && $0 ~ /^\t(lda[ \t]+\[r[0-7]\]|ldy)/ { found = 1 }
                    { prev = $0 } END { exit !found }' "$W/farword.s"; then
                pass=$((pass + 1))
            else
                echo "c/farword.c, -O: low() or lowat() loads a far long's high word it doesn't use (or no farword.s)"
                fail=$((fail + 1))
            fi
            # oocc#148: vlow()'s volatile long keeps both its reads
            if [ -f "$W/farword.s" ] && grep -q '^\.proc.*_vlow' "$W/farword.s" &&
                awk '/^\.proc\t_vlow:/ { p = 1 } /^\.endproc/ { p = 0 } /\.dbg/ { next }
                    p && prev ~ /lda[ \t]+\[r[0-7]\],y$/ && $0 ~ /lda[ \t]+\[r[0-7]\]$/ { found = 1 }
                    { prev = $0 } END { exit !found }' "$W/farword.s"; then
                pass=$((pass + 1))
            else
                echo "c/farword.c, -O: vlow() drops a volatile far long's high-word read (or no farword.s)"
                fail=$((fail + 1))
            fi
        fi
        # oocc#101, PromoteSlots by the kind of loop: counted()'s counted loops keep a word in r4-r7
        if [ -f "$W/loopkind.s" ] && grep -q '^\.proc.*_counted' "$W/loopkind.s" &&
            awk '/^\.proc\t_counted/ { p = 1 } /^\.endproc/ { p = 0 } /\.dbg/ { next }
                p && /^\t[a-z]+[ \t]+r[4-7]/ { found = 1 } END { exit !found }' "$W/loopkind.s"; then
            pass=$((pass + 1))
        else
            echo "c/loopkind.c, -O: counted() keeps no word in r4-r7 (or no loopkind.s)"
            fail=$((fail + 1))
        fi
        # oocc#126, Inline: tiny()'s accessor inlined, and geta(), called only directly, not output
        if [ -f "$W/inline.s" ] && grep -q '^\.proc.*_tiny' "$W/inline.s" &&
            ! grep -q '^\.proc.*_geta:' "$W/inline.s" &&
            ! awk '/^\.proc\t_tiny/ { p = 1 } /^\.endproc/ { p = 0 } p && /jsl/ { found = 1 } END { exit !found }' \
                "$W/inline.s"; then
            pass=$((pass + 1))
        else
            echo "c/inline.c, -O: tiny() calls geta(), or geta() is output (or no inline.s)"
            fail=$((fail + 1))
        fi
        # oocc#127, Unroll: twice()'s counted loop has its body twice, once()'s, with a break, once
        got=$(awk '/^\.proc\t_(twice|once):/ { p = $2; sub(/:$/, "", p); n[p] = 0 } /^\.endproc/ { p = "" }
                   p != "" && /jsl[ \t]+(f:)?_mark$/ { n[p]++ } END { printf "%s %s", n["_twice"], n["_once"] }' \
                  "$W/unroll.s" 2>/dev/null)
        if [ "$got" = "2 1" ]; then
            pass=$((pass + 1))
        else
            echo "c/unroll.c, -O: calls of mark() in twice() and once(): '${got:-no unroll.s}', not '2 1'"
            fail=$((fail + 1))
        fi
        # oocc#127, Unroll: halve()'s while (n--), its body never naming n, halves n in place, twice (n loaded, shifted
        # right and stored back, n the slot the loop's test decrements); whiledown()'s, read in it, doesn't
        got=$(awk 'function op(l) { sub(/^[^\t]*\t[a-z]+[ \t]+/, "", l); return l }
                   /^\.proc\t_(halve|whiledown):/ { p = $2; sub(/:$/, "", p); a = b = "" }
                   /^\.endproc/ { p = "" } /\.dbg/ { next }
                   p != "" && /^[^ \t]*\t(lda|lsr|dec|sta)[ \t]/ {
                       if (b ~ /\tlda[ \t]/ && a ~ /\tlsr[ \t]+a$/ && $0 ~ /\tsta[ \t]/ && op(b) == op($0)) h[p, op($0)]++
                       if (b ~ /\tlda[ \t]/ && a ~ /\tdec[ \t]+a$/ && $0 ~ /\tsta[ \t]/ && op(b) == op($0)) d[p, op($0)] = 1
                   }
                   p != "" && /^[^ \t]*\t[a-z]/ { b = a; a = $0 }
                   END { for (k in h) { split(k, f, SUBSEP); if (d[k] && h[k] == 2) n[f[1]]++ }
                         printf "%s %s", (n["_halve"] > 0? "halved" : "not"), (n["_whiledown"] > 0? "halved" : "not") }' \
                  "$W/unroll.s" 2>/dev/null)
        if [ "$got" = "halved not" ]; then
            pass=$((pass + 1))
        else
            echo "c/unroll.c, -O: halve() and whiledown(): '${got:-no unroll.s}', not 'halved not'"
            fail=$((fail + 1))
        fi
        # oocc#152, oocc#156, UnusedWrites: a long's half loaded and dropped no longer loaded, a volatile long's still
        got=$(awk '/^\.proc\t_(mlow|fhigh|mlowat|fhighat|vmlow|vfhigh|mhigh|vmhigh):/ { p = $2; sub(/:$/, "", p); n[p] = 0 }
                   /^\.endproc/ { p = "" } /\.dbg/ { next }
                   p != "" && $0 ~ /^\t(lda|ldx)[ \t]+(a:[^ \t]*\$[0-9A-F]+,y|\[r[0-7]\](,y)?)$/ { n[p]++ }
                   END { printf "%s %s %s %s %s %s %s %s", n["_mlow"], n["_fhigh"], n["_mlowat"], n["_fhighat"],
                         n["_vmlow"], n["_vfhigh"], n["_mhigh"], n["_vmhigh"] }' "$W/deadload.s" 2>/dev/null)
        if [ "$got" = "1 1 1 1 2 2 1 2" ]; then
            pass=$((pass + 1))
        else
            echo "c/deadload.c, -O: loads through the pointer in mlow() fhigh() mlowat() fhighat() vmlow() vfhigh()" \
                "mhigh() vmhigh(): '${got:-no deadload.s}', not '1 1 1 1 2 2 1 2'"
            fail=$((fail + 1))
        fi
        # oocc#164, UnusedWrites: a far pointer stepped through a pointer as a statement has no load after its step's
        # store, its unused high word; used()'s, whose value is returned, vstep()'s volatile pointer's and vback()'s
        # volatile struct's member keep it
        got=$(awk '/^\.proc\t_(step|back|used|vstep|vback):/ { p = $2; sub(/:$/, "", p); s[p] = 0; n[p] = 0 }
                   /^\.endproc/ { p = "" } /\.dbg/ { next }
                   p != "" && $0 ~ /^\tsta[ \t]+\[r[0-7]\]/ { s[p] = 1 }
                   p != "" && s[p] && $0 ~ /^\tlda[ \t]+\[r[0-7]\]/ { n[p]++ }
                   END { printf "%s %s %s %s %s", n["_step"], n["_back"], n["_used"], n["_vstep"], n["_vback"] }' \
                  "$W/farstep.s" 2>/dev/null)
        if [ "$got" = "0 0 1 1 1" ]; then
            pass=$((pass + 1))
        else
            echo "c/farstep.c, -O: loads after the step's store in step() back() used() vstep() vback():" \
                "'${got:-no farstep.s}', not '0 0 1 1 1'"
            fail=$((fail + 1))
        fi
        # oocc#99, DupExt: isnl()'s and isminus()'s char converted once, not twice in a row
        got=$(awk '/^\.proc\t_(isnl|isminus):/ { p = $2 } /^\.endproc/ { p = "" } /\.dbg/ { next }
                   p != "" && $0 ~ /^\tand[ \t]+#\$00FF$/ && (prev ~ /and[ \t]+#\$00FF$/ || prev ~ /sbc[ \t]+#\$0080$/) {
                       print p }
                   { prev = $0 }' "$W/dupext.s" 2>/dev/null | sort -u | tr '\n' ' ')
        if [ -f "$W/dupext.s" ] && grep -q '^\.proc.*_isminus' "$W/dupext.s" && [ -z "$got" ]; then
            pass=$((pass + 1))
        else
            echo "c/dupext.c, -O: a conversion twice in a row in ${got:-(no dupext.s)}"
            fail=$((fail + 1))
        fi ;;
esac
# oocc#151: volcast.c's volatile objects read whole through a narrowing cast: wint() and wchar() load through their
# pointer twice (the long's two words), ichar() once (the int's 16 bits), in every model, plain and -O
got=$(awk '/^\.proc\t_(wint|wchar|ichar):/ { p = $2; sub(/:$/, "", p); n[p] = 0 } /^\.endproc/ { p = "" } /\.dbg/ { next }
           p != "" && $0 ~ /^\t(lda|ldx)[ \t]+(a:\$[0-9A-F]+,y|\[r[0-7]\](,y)?|\(r[0-7]\),y)$/ { n[p]++ }
           END { printf "%s %s %s", n["_wint"], n["_wchar"], n["_ichar"] }' "$W/volcast.s" 2>/dev/null)
if [ "$got" = "2 2 1" ]; then
    pass=$((pass + 1))
else
    echo "c/volcast.c: loads through the pointer in wint(), wchar(), ichar(): '${got:-no volcast.s}', not '2 2 1'"
    fail=$((fail + 1))
fi
# oocc#176: bool.c's storeb(), a comparison stored into a bool, is storec()'s code, the same comparison stored into an
# unsigned char, without its narrowing ("and #$00FF"): a value already 0 or 1 is stored with no test, in every model,
# plain and -O
body() {
    awk -v f="$1" '$0 ~ "^\\.proc\t_" f ":" { p = 1; next } /^\.endproc/ { p = 0 } /\.dbg/ { next } p' "$W/bool.s" |
        sed -e 's/^L[0-9A-F]*://' -e "s/_$2\$/V/" | grep -v -e '^[[:space:]]*$' -e '^[[:space:]]*and[[:space:]]*#\$00FF$'
}
if [ -f "$W/bool.s" ] && [ -n "$(body storeb flag)" ] && [ "$(body storeb flag)" = "$(body storec cflag)" ]; then
    pass=$((pass + 1))
else
    echo "c/bool.c: storeb() isn't storec()'s code without its narrowing (or no bool.s)"
    fail=$((fail + 1))
fi
CYCLES=10000000
for t in "$H"/lean/*.c; do
    n=$(basename "$t" .c)
    expect=$(sed -n 's/.*expect: \([0-9][0-9]*\).*/\1/p' "$t" | head -1)
    if [ -z "$expect" ]; then
        echo "lean/$n.c: no 'expect: N' comment"
        fail=$((fail + 1))
    elif ! one "$t" "$expect"; then
        fail=$((fail + 1))
    elif ! cmp -s "$W/$n.out" "${t%.c}.out"; then
        echo "lean/$n: its output isn't lean/$n.out: '$(cat "$W/$n.out")'"
        fail=$((fail + 1))
    elif [ "$n" = unclosed ] && [ "$(cat "$W/run.$n/LEAN.TXT" 2>/dev/null)" != "held after exit" ]; then
        echo "lean/unclosed: LEAN.TXT, never closed, holds '$(cat "$W/run.$n/LEAN.TXT" 2>/dev/null)'"
        fail=$((fail + 1))
    else
        pass=$((pass + 1))
    fi
done
# Constructor tables (oocc#116): two C modules and two assembly ones, one table of constructors and one of far data
C=$H/condes
sed 's/^FEATURES {$/&\
    CONDES: type = 3, label = _condes_data, count = __CONDES_DATA_COUNT__, segment = RODATA, entrysize = 4;/' \
    "$L/$CFGNAME.cfg" >"$W/condes.cfg"
if ! grep -q '^    CONDES: type = 3,' "$W/condes.cfg"; then
    echo "condes: $CFGNAME.cfg has no FEATURES block to add the data table to"
    fail=$((fail + 1))
elif ! { "$BIN/cc65" $MODEL $OOCC_OPT $INC -DCONDES_ASM -o "$W/condes-main.s" "$C/main.c" &&
        "$BIN/cc65" $MODEL $OOCC_OPT $INC --code-name CODE2 -o "$W/condes-other.s" "$C/other.c" &&
        "$BIN/ca65" -o "$W/condes-main.o" "$W/condes-main.s" &&
        "$BIN/ca65" -o "$W/condes-other.o" "$W/condes-other.s" &&
        "$BIN/ca65" -o "$W/condes-early.o" "$C/early.s" &&
        "$BIN/ca65" -o "$W/condes-data2.o" "$C/data2.s" &&
        "$BIN/ld65" -C "$W/condes.cfg" -o "$W/condes.bin" "$W/condes-main.o" "$W/condes-other.o" \
            "$W/condes-early.o" "$W/condes-data2.o" "$L/$LIBNAME.lib" &&
        "${HOSTCC:-gcc}" -std=c99 -O1 -o "$W/condes-host" "$C/main.c" "$C/other.c"; } >"$W/condes.log" 2>&1; then
    echo "condes: the build failed: $(cat "$W/condes.log")"
    fail=$((fail + 1))
else
    set +e
    (cd "$W" && "$RUN816" -x 10000000 condes.bin </dev/null >condes.out 2>&1)
    rc=$?
    "$W/condes-host" >"$W/condes-host.out" 2>&1
    hrc=$?
    set -e
    if [ "$rc" -ne 0 ] || [ "$hrc" -ne 0 ] || ! cmp -s "$W/condes.out" "$W/condes-host.out"; then
        echo "condes: exit $rc (the host's $hrc), said '$(cat "$W/condes.out")', the host '$(cat "$W/condes-host.out")'"
        fail=$((fail + 1))
    else
        pass=$((pass + 1))
    fi
fi
# Objective-C (oocc#117, oocc#118): two modules of classes and a category, against the host's build
C=$H/objc
if ! { "$BIN/cc65" $MODEL $OOCC_OPT $INC -W -unused-param --objc -o "$W/objc-main.s" "$C/main.c" &&
        "$BIN/cc65" $MODEL $OOCC_OPT $INC -W -unused-param -o "$W/objc-sub.s" "$C/sub.m" &&
        "$BIN/cc65" $MODEL $OOCC_OPT $INC -W -unused-param --objc -o "$W/objc-api.s" "$C/api.c" &&
        "$BIN/cc65" $MODEL $OOCC_OPT $INC -W -unused-param -o "$W/objc-base.s" "$C/base.m" &&
        "$BIN/cc65" $MODEL $OOCC_OPT $INC -W -unused-param -o "$W/objc-asub.s" "$C/asub.m" &&
        "$BIN/cc65" $MODEL $OOCC_OPT $INC -W -unused-param -o "$W/objc-proto.s" "$C/proto.m" &&
        "$BIN/cc65" $MODEL $OOCC_OPT $INC -W -unused-param -o "$W/objc-nsobject.s" "$C/nsobject.m" &&
        "$BIN/cc65" $MODEL $OOCC_OPT $INC -W -unused-param -o "$W/objc-refcount.s" "$C/refcount.m" &&
        "$BIN/cc65" $MODEL $OOCC_OPT $INC -W -unused-param -o "$W/objc-pool.s" "$C/pool.m" &&
        "$BIN/cc65" $MODEL $OOCC_OPT $INC -W -unused-param -o "$W/objc-arpool.s" "$C/arpool.m" &&
        "$BIN/cc65" $MODEL $OOCC_OPT $INC -W -unused-param -o "$W/objc-strings.s" "$C/strings.m" &&
        "$BIN/ca65" -o "$W/objc-main.o" "$W/objc-main.s" &&
        "$BIN/ca65" -o "$W/objc-sub.o" "$W/objc-sub.s" &&
        "$BIN/ca65" -o "$W/objc-api.o" "$W/objc-api.s" &&
        "$BIN/ca65" -o "$W/objc-base.o" "$W/objc-base.s" &&
        "$BIN/ca65" -o "$W/objc-asub.o" "$W/objc-asub.s" &&
        "$BIN/ca65" -o "$W/objc-proto.o" "$W/objc-proto.s" &&
        "$BIN/ca65" -o "$W/objc-nsobject.o" "$W/objc-nsobject.s" &&
        "$BIN/ca65" -o "$W/objc-refcount.o" "$W/objc-refcount.s" &&
        "$BIN/ca65" -o "$W/objc-pool.o" "$W/objc-pool.s" &&
        "$BIN/ca65" -o "$W/objc-arpool.o" "$W/objc-arpool.s" &&
        "$BIN/ca65" -o "$W/objc-strings.o" "$W/objc-strings.s" &&
        "$BIN/ca65" -o "$W/objc-baseclass.o" "$C/baseclass.s" &&
        "$BIN/ca65" -o "$W/objc-subclass.o" "$C/subclass.s" &&
        "$BIN/ld65" -C "$L/$CFGNAME.cfg" -o "$W/objc.bin" "$W/objc-main.o" "$W/objc-sub.o" "$W/objc-api.o" \
            "$W/objc-base.o" "$W/objc-asub.o" "$W/objc-proto.o" "$W/objc-nsobject.o" "$W/objc-refcount.o" \
            "$W/objc-pool.o" "$W/objc-arpool.o" "$W/objc-strings.o" "$W/objc-baseclass.o" "$W/objc-subclass.o" \
            "$L/$LIBNAME.lib" &&
        "${HOSTCC:-gcc}" -std=c99 -O1 -idirafter "$H/../../include" -o "$W/objc-host" "$C/main.c" "$C/sub.c" \
            "$C/api.c" "$C/base.c" "$C/asub.c" "$C/proto.c" "$C/nsobject.c" "$C/refcount.c" "$C/pool.c" \
            "$C/arpool.c" "$C/strings.c" "$C/foundation.c" "$C/host.c"; } >"$W/objc.log" 2>&1; then
    echo "objc: the build failed: $(cat "$W/objc.log")"
    fail=$((fail + 1))
else
    set +e
    (cd "$W" && "$RUN816" -x 10000000 objc.bin </dev/null >objc.out 2>&1)
    rc=$?
    "$W/objc-host" >"$W/objc-host.out" 2>&1
    hrc=$?
    set -e
    if [ "$rc" -ne 0 ] || [ "$hrc" -ne 0 ] || ! cmp -s "$W/objc.out" "$W/objc-host.out"; then
        echo "objc: exit $rc (the host's $hrc), said:"
        diff "$W/objc-host.out" "$W/objc.out" | head -20
        fail=$((fail + 1))
    else
        pass=$((pass + 1))
    fi
fi
# Message expressions (oocc#117), each a program of its own that exits 0, in every model, plain and -O:
# objc/send_order, the receiver evaluated first, then the arguments left to right, each once, nil's too (a receiver
# or an argument evaluated twice, or in another order than section 14 states); objc/send_id, sends to an id typed by
# the selector's first declaration, a long argument and result, a struct result and a char argument (the wrong
# prototype putting an argument where the method doesn't read it); objc/selector_expr, @selector's number the method
# list's, sel_registerName's and named so (the front end's mangling disagreeing with ld65's); objc/init_bracket, a '['
# in an initializer a message or a designator by the owner's rule (one taken for the other)
for t in send_order send_id selector_expr init_bracket; do
    if one "$C/$t.m" 0; then
        pass=$((pass + 1))
    else
        echo "objc/$t: failed (above)"
        fail=$((fail + 1))
    fi
done
# Objective-C (oocc#184): a method Base lacks, with no doesNotRecognizeSelector:, ends abort.c's program by abort()
if ! { "$BIN/cc65" $MODEL $OOCC_OPT $INC -W -unused-param -DOBJC_ABORT -o "$W/objca-main.s" "$C/main.c" &&
        "$BIN/cc65" $MODEL $OOCC_OPT $INC -W -unused-param --objc -o "$W/objca-abort.s" "$C/abort.c" &&
        "$BIN/ca65" -o "$W/objca-main.o" "$W/objca-main.s" &&
        "$BIN/ca65" -o "$W/objca-abort.o" "$W/objca-abort.s" &&
        "$BIN/ld65" -C "$L/$CFGNAME.cfg" -o "$W/objca.bin" "$W/objca-abort.o" "$W/objca-main.o" "$W/objc-sub.o" \
            "$W/objc-api.o" "$W/objc-base.o" "$W/objc-asub.o" "$W/objc-baseclass.o" "$W/objc-subclass.o" \
            "$L/$LIBNAME.lib"; } >"$W/objca.log" 2>&1; then
    echo "objc abort: the build failed: $(cat "$W/objca.log")"
    fail=$((fail + 1))
else
    set +e
    (cd "$W" && "$RUN816" -x 10000000 objca.bin </dev/null >objca.out 2>&1)
    rc=$?
    set -e
    if [ "$rc" -ne 1 ] || ! grep -qx "objc: Base doesn't respond to twice:" "$W/objca.out"; then
        echo "objc abort: exit $rc, not abort()'s 1 after the runtime's line, said: $(cat "$W/objca.out")"
        fail=$((fail + 1))
    else
        pass=$((pass + 1))
    fi
fi
# Objective-C (oocc#188), objc/unknown: a send of a selector nothing has, to an object of NSObject's subclass Lost,
# reaches Lost's -doesNotRecognizeSelector:, then NSObject's, which names it and aborts, once (NSObject's missing,
# or returning, and the runtime saying it again); to the class Lost (CLASS_SEND), the root's instance method, by the
# root's metaclass's superclass: unknown.m's category of NSObject replacing it says so, then the same line once (the
# runtime's own line has no marker)
for k in object class; do
    if [ "$k" = class ]; then
        ONE_OPTS=-DCLASS_SEND
        want=$(printf '%s\n%s' "NSObject (Marker)'s -doesNotRecognizeSelector:" "objc: Lost doesn't respond to vanish")
    else
        ONE_OPTS=
        want=$(printf '%s\n%s' "Lost's -doesNotRecognizeSelector:" "objc: Lost doesn't respond to vanish")
    fi
    if one "$C/unknown.m" 1 && [ "$(grep -v '^Abnormal termination' "$W/unknown.out")" = "$want" ]; then
        pass=$((pass + 1))
    else
        echo "objc/unknown ($k): said '$(cat "$W/unknown.out")', not '$want'"
        fail=$((fail + 1))
    fi
done
ONE_OPTS=
# Objective-C (oocc#186), objc/records_match: the front end's records for base.m and asub.m are the ones written by
# hand before it (oldrecords.s), field by field: records.c's program, linked with them (main.c without its main())
if ! { "$BIN/cc65" $MODEL $OOCC_OPT $INC -W -unused-param -o "$W/objcr-records.s" "$C/records.c" &&
        "$BIN/ca65" -o "$W/objcr-records.o" "$W/objcr-records.s" &&
        "$BIN/ca65" -o "$W/objcr-old.o" "$C/oldrecords.s" &&
        "$BIN/ld65" -C "$L/$CFGNAME.cfg" -o "$W/objcr.bin" "$W/objcr-records.o" "$W/objca-main.o" "$W/objc-sub.o" \
            "$W/objc-api.o" "$W/objc-base.o" "$W/objc-asub.o" "$W/objc-baseclass.o" "$W/objc-subclass.o" \
            "$W/objcr-old.o" "$L/$LIBNAME.lib"; } >"$W/objcr.log" 2>&1; then
    echo "objc/records_match: the build failed: $(cat "$W/objcr.log")"
    fail=$((fail + 1))
else
    set +e
    (cd "$W" && "$RUN816" -x 10000000 objcr.bin </dev/null >objcr.out 2>&1)
    rc=$?
    set -e
    if [ "$rc" -ne 0 ]; then
        echo "objc/records_match: exit $rc, the front end's records differ from the old ones: $(cat "$W/objcr.out")"
        fail=$((fail + 1))
    else
        pass=$((pass + 1))
    fi
fi
# abort() and SIGABRT's handlers (oocc#196), test/oodos/abort.c, each case by its argument: no handler and a handler
# that returns end abort() with 1; raise() with a handler that returns goes on (5); a handler left by longjmp is back
# at setjmp from abort() (6) and raise() (7); and a second abort() after the jump takes the default (1)
CYCLES=10000000
for c in none:1 returns:1 raise:5 jump:6 raisejump:7 again:1; do
    if one "$H/../oodos/abort.c" "${c#*:}" "${c%:*}"; then
        pass=$((pass + 1))
    else
        echo "abort.c ${c%:*}: failed (above)"
        fail=$((fail + 1))
    fi
done
# cl65 for run816: target none adds no library, --model reaches the compiler (a MEDIUM object doesn't link
# with the large library), and ld65 finds the config and library by name
set +e
"$BIN/cl65" $MODEL $OOCC_OPT -C "$CFGNAME.cfg" -o "$W/cl65.bin" "$H/c/ret42.c" "$LIBNAME.lib" >"$W/cl65.log" 2>&1 &&
    "$RUN816" -x 10000000 "$W/cl65.bin" >>"$W/cl65.log" 2>&1
rc=$?
set -e
if [ "$rc" -eq 42 ]; then
    pass=$((pass + 1))
else
    echo "cl65 -C $CFGNAME.cfg ret42.c $LIBNAME.lib: exit $rc, expected 42: $(cat "$W/cl65.log")"
    fail=$((fail + 1))
fi
# oocc#173: cl65 passes --int-enums to the compiler: c/intenums.c built by cl65 with it, and -DINT_ENUMS, exits 0
set +e
"$BIN/cl65" $MODEL $OOCC_OPT --int-enums -DINT_ENUMS -I "$H/../../include" -C "$CFGNAME.cfg" -o "$W/cl65ie.bin" \
    "$H/c/intenums.c" "$LIBNAME.lib" >"$W/cl65ie.log" 2>&1 &&
    "$RUN816" -x 10000000 "$W/cl65ie.bin" >>"$W/cl65ie.log" 2>&1
rc=$?
set -e
if [ "$rc" -eq 0 ]; then
    pass=$((pass + 1))
else
    echo "cl65 --int-enums intenums.c: exit $rc, expected 0: $(cat "$W/cl65ie.log")"
    fail=$((fail + 1))
fi
# oocc#185, objc/plain_m: a .m file of plain C, built by cl65, must print and exit what its .c twin (the same file
# copied to plain_m.c) does, and exit 7, in every model, plain and -O: it guards cl65 handing a .m file on to cc65
cp "$H/objc/plain_m.m" "$W/plain_m.m"
cp "$H/objc/plain_m.m" "$W/plain_m.c"
set +e
for x in m c; do
    "$BIN/cl65" $MODEL $OOCC_OPT $INC -C "$CFGNAME.cfg" -o "$W/plain_$x.bin" "$W/plain_m.$x" "$LIBNAME.lib" \
        >"$W/plain_$x.log" 2>&1 &&
        (cd "$W" && "$RUN816" -x 10000000 "plain_$x.bin" </dev/null >"plain_$x.out" 2>&1)
    echo "exit $?" >>"$W/plain_$x.out"
done
set -e
if [ -s "$W/plain_m.bin" ] && cmp -s "$W/plain_m.out" "$W/plain_c.out" && grep -q "^exit 7$" "$W/plain_m.out"; then
    pass=$((pass + 1))
else
    echo "objc/plain_m: the .m build gave '$(cat "$W/plain_m.out")' ($(cat "$W/plain_m.log")), the .c '$(cat "$W/plain_c.out")'"
    fail=$((fail + 1))
fi
# The checks that depend on neither the model nor -O run once, in MEDIUM without OOCC_OPT (ci/check.sh's first
# run): the convention's calls, HelperReads's names, emptydef.s, err/'s files, the model options and the bare names
if [ "${OOCC_MODEL:-medium}" != medium ] || [ -n "$OOCC_OPT" ]; then
    rm -rf "$W"
    echo "native 65816 tests: $pass passed, $fail failed (the checks run once are MEDIUM's, without OOCC_OPT)"
    [ "$fail" -eq 0 ]
    exit
fi
# oocc#176: _Bool is C99's: --standard c89 refuses it (no keyword there), c99 and cc65's default take it; and
# <stdbool.h>'s bool compiles in all three (c89's an unsigned char, the header's typedef)
printf '_Bool b = 2;\nint main (void) { return b - 1; }\n' >"$W/bool89.c"
printf '#include <stdbool.h>\nbool b = true;\nint main (void) { return b - 1; }\n' >"$W/stdbool89.c"
if ! "$BIN/cc65" --standard c89 -o "$W/bool89.s" "$W/bool89.c" >"$W/bool89.log" 2>&1 &&
    "$BIN/cc65" --standard c99 -o "$W/bool99.s" "$W/bool89.c" >>"$W/bool89.log" 2>&1 &&
    "$BIN/cc65" -o "$W/boolcc.s" "$W/bool89.c" >>"$W/bool89.log" 2>&1 &&
    "$BIN/cc65" --standard c89 $INC -o "$W/stdbool89.s" "$W/stdbool89.c" >>"$W/bool89.log" 2>&1 &&
    "$BIN/cc65" --standard c99 $INC -o "$W/stdbool99.s" "$W/stdbool89.c" >>"$W/bool89.log" 2>&1 &&
    "$BIN/cc65" $INC -o "$W/stdboolcc.s" "$W/stdbool89.c" >>"$W/bool89.log" 2>&1; then
    pass=$((pass + 1))
else
    echo "_Bool: --standard c89 should refuse it, c99 and the default take it, and stdbool.h's bool compile in each: $(cat "$W/bool89.log")"
    fail=$((fail + 1))
fi
# oocc#122: c/desig.c's and c/complit.c's values are C's: the host's gcc -std=c99 build of each exits 0 too; and
# oocc#213's c/cliteral_recursive.c's and c/cliteral_far.c's
for n in desig complit cliteral_recursive cliteral_far; do
    set +e
    "${HOSTCC:-gcc}" -std=c99 -w -o "$W/$n-host" "$H/c/$n.c" >"$W/$n-host.log" 2>&1 && "$W/$n-host" >>"$W/$n-host.log" 2>&1
    rc=$?
    set -e
    if [ "$rc" -eq 0 ]; then
        pass=$((pass + 1))
    else
        echo "c/$n.c, the host's gcc build: exit $rc, expected 0: $(cat "$W/$n-host.log")"
        fail=$((fail + 1))
    fi
done
# oocc#185, objc/import_once: objc/import_once.m #imports its header twice and #includes it after, #includes a second
# and #imports it after (R239-3), and #imports a third as "import_once3.h" and as <import_once3.h>, -I naming its
# folder another way, in Objective-C, and copied to import_once.c in C, where the quoted one is found through a link to
# it (R239-1): it must compile, each header read once (none has a guard, so a second reading defines its struct and
# its object again, each an error)
cp "$H/objc/import_once.m" "$W/import_once.c"
ln -s "$H/objc/import_once3.h" "$W/import_once3.h"
if msgs=$("$BIN/cc65" -I "$H/objc/../objc" -o "$W/import_once-m.s" "$H/objc/import_once.m" 2>&1 &&
        "$BIN/cc65" -I "$H/objc/../objc" -o "$W/import_once-c.s" "$W/import_once.c" 2>&1) && [ -z "$msgs" ]; then
    pass=$((pass + 1))
else
    echo "objc/import_once: the header was read again, or other messages: $msgs"
    fail=$((fail + 1))
fi
# oocc#185, objc/objc_macro: __OBJC__ is 1 for objc/objc_macro.m, not defined for it copied to objc_macro.c, and 1
# for that .c file with --objc (its #error stops the compile when the mode is wrong)
cp "$H/objc/objc_macro.m" "$W/objc_macro.c"
if msgs=$("$BIN/cc65" -DEXPECT=1 -o "$W/objc_macro-m.s" "$H/objc/objc_macro.m" 2>&1 &&
        "$BIN/cc65" -DEXPECT=0 -o "$W/objc_macro-c.s" "$W/objc_macro.c" 2>&1 &&
        "$BIN/cc65" --objc -DEXPECT=1 -o "$W/objc_macro-o.s" "$W/objc_macro.c" 2>&1) && [ -z "$msgs" ]; then
    pass=$((pass + 1))
else
    echo "objc/objc_macro: __OBJC__ is wrong for .m, for .c, or for .c with --objc: $msgs"
    fail=$((fail + 1))
fi
# oocc#185: test/oocc/err/objc_at.m must be refused, one error on each line marked ERR (an Objective-C '@' construct,
# not built yet, each skipped whole) and no other message, writing no output
want=$(grep -n 'ERR \*/' "$H/err/objc_at.m" | cut -d: -f1 | tr '\n' ' ')
msgs=$("$BIN/cc65" -o "$W/err-objc_at.s" "$H/err/objc_at.m" 2>&1 || true)
got=$(echo "$msgs" | sed -n 's/.*err\/objc_at\.m:\([0-9]*\): Error: .*/\1/p' | tr '\n' ' ')
if [ -n "$want" ] && [ "$want" = "$got" ] && [ ! -e "$W/err-objc_at.s" ] &&
    echo "$msgs" | grep -q "^$(echo "$want" | wc -w | tr -d ' ') errors and 0 warnings generated"; then
    pass=$((pass + 1))
else
    echo "err/objc_at.m: errors on lines '$got', expected '$want'; or other messages; or it wrote output: $msgs"
    fail=$((fail + 1))
fi
# oocc#189: test/oocc/err/objc_string.m must be refused, one error on each line marked ERR, each saying why: an
# @"..." with no NSString's @interface seen (in code, split in two, and in an initializer), and a wide @L"..."; no
# other message, writing no output (a literal compiled silently, or refused as not built)
want=$(grep -n 'ERR \*/' "$H/err/objc_string.m" | cut -d: -f1 | tr '\n' ' ')
msgs=$("$BIN/cc65" $INC -o "$W/err-objc_string.s" "$H/err/objc_string.m" 2>&1 || true)
got=$(echo "$msgs" | sed -n "s/.*err\/objc_string\.m:\([0-9]*\): Error: .*\(NSString's @interface\|is not allowed\).*/\1/p" |
    tr '\n' ' ')
if [ -n "$want" ] && [ "$want" = "$got" ] && [ ! -e "$W/err-objc_string.s" ] &&
    echo "$msgs" | grep -q "^$(echo "$want" | wc -w | tr -d ' ') errors and 0 warnings generated"; then
    pass=$((pass + 1))
else
    echo "err/objc_string.m: errors on lines '$got', expected '$want'; or other messages; or it wrote output: $msgs"
    fail=$((fail + 1))
fi
# oocc#248: test/oocc/err/arpool-into.m must be refused, one error on each line marked ERR (a jump into an
# @autoreleasepool block, by a goto forward, a goto back, a case label and a default label; @autoreleasepool with no
# block) and no other message, writing no output
want=$(grep -n 'ERR \*/' "$H/err/arpool-into.m" | cut -d: -f1 | tr '\n' ' ')
msgs=$("$BIN/cc65" -o "$W/err-arpool-into.s" "$H/err/arpool-into.m" 2>&1 || true)
got=$(echo "$msgs" | sed -n 's/.*err\/arpool-into\.m:\([0-9]*\): Error: .*/\1/p' | sort -n | tr '\n' ' ')
if [ -n "$want" ] && [ "$want" = "$got" ] && [ ! -e "$W/err-arpool-into.s" ] &&
    echo "$msgs" | grep -q "^$(echo "$want" | wc -w | tr -d ' ') errors and 0 warnings generated"; then
    pass=$((pass + 1))
else
    echo "err/arpool-into.m: errors on lines '$got', expected '$want'; or other messages; or it wrote output: $msgs"
    fail=$((fail + 1))
fi
# oocc#249: test/oocc/err/instancetype-send.m must compile, one warning on each line marked WARN (a method the class
# lacks, sent through an instancetype result: [[Foo alloc] init], [Foo new], a subclass's and super's) and no other
# message; test/oocc/err/instancetype-place.m must be refused, one error on each line marked ERR (instancetype
# anywhere but a method's result, alone) and no other message, writing no output
wantw=$(grep -n 'WARN \*/' "$H/err/instancetype-send.m" | cut -d: -f1 | tr '\n' ' ')
msgs=$("$BIN/cc65" $INC -o "$W/err-instancetype-send.s" "$H/err/instancetype-send.m" 2>&1) && ok=1 || ok=0
gotw=$(echo "$msgs" | sed -n 's/.*err\/instancetype-send\.m:\([0-9]*\): Warning: .*/\1/p' | sort -n | tr '\n' ' ')
if [ "$ok" = 1 ] && [ -n "$wantw" ] && [ "$wantw" = "$gotw" ] && [ -s "$W/err-instancetype-send.s" ] &&
    [ "$(echo "$msgs" | grep -c .)" -eq "$(echo "$wantw" | wc -w)" ]; then
    pass=$((pass + 1))
else
    echo "err/instancetype-send.m: warnings on lines '$gotw', expected '$wantw'; or other messages; or no output: $msgs"
    fail=$((fail + 1))
fi
# R253-2: test/oocc/err/instancetype-compiles.m must compile with no message at all, warning or error (a subclass's
# result kept as its superclass, ?: of object pointers by Objective-C's rule, typedef id instancetype)
if msgs=$("$BIN/cc65" $INC -o "$W/err-instancetype-compiles.s" "$H/err/instancetype-compiles.m" 2>&1) &&
    [ -z "$msgs" ] && [ -s "$W/err-instancetype-compiles.s" ]; then
    pass=$((pass + 1))
else
    echo "err/instancetype-compiles.m: a message, or no output: $msgs"
    fail=$((fail + 1))
fi
want=$(grep -n 'ERR \*/' "$H/err/instancetype-place.m" | cut -d: -f1 | tr '\n' ' ')
msgs=$("$BIN/cc65" $INC -o "$W/err-instancetype-place.s" "$H/err/instancetype-place.m" 2>&1 || true)
got=$(echo "$msgs" | sed -n 's/.*err\/instancetype-place\.m:\([0-9]*\): Error: .*/\1/p' | sort -n | tr '\n' ' ')
if [ -n "$want" ] && [ "$want" = "$got" ] && [ ! -e "$W/err-instancetype-place.s" ] &&
    echo "$msgs" | grep -q "^$(echo "$want" | wc -w | tr -d ' ') errors and 0 warnings generated"; then
    pass=$((pass + 1))
else
    echo "err/instancetype-place.m: errors on lines '$got', expected '$want'; or other messages; or it wrote output: $msgs"
    fail=$((fail + 1))
fi
# oocc#186: test/oocc/err/objc_class.m must be refused, one error on each line marked ERR (a class declared or
# implemented twice, a superclass with no @interface, a method no @interface declares, one defined with other types
# than its declaration's, a C declaration in a class's body, an @interface in a function, oocc#188: instance
# variables in an @implementation with braces inside them, skipped whole) and one warning on each
# line marked WARN (a declared method never defined, a class pointer's const dropped), and no other message, writing
# no output
want=$(grep -n 'ERR \*/' "$H/err/objc_class.m" | cut -d: -f1 | tr '\n' ' ')
wantw=$(grep -n 'WARN \*/' "$H/err/objc_class.m" | cut -d: -f1 | tr '\n' ' ')
msgs=$("$BIN/cc65" $INC -o "$W/err-objc_class.s" "$H/err/objc_class.m" 2>&1 || true)
got=$(echo "$msgs" | sed -n 's/.*err\/objc_class\.m:\([0-9]*\): Error: .*/\1/p' | sort -n | tr '\n' ' ')
gotw=$(echo "$msgs" | sed -n 's/.*err\/objc_class\.m:\([0-9]*\): Warning: .*/\1/p' | sort -n | tr '\n' ' ')
if [ -n "$want" ] && [ "$want" = "$got" ] && [ "$wantw" = "$gotw" ] && [ ! -e "$W/err-objc_class.s" ] &&
    echo "$msgs" | grep -q "^$(echo "$want" | wc -w | tr -d ' ') errors and $(echo "$wantw" | wc -w | tr -d ' ') warnings generated"; then
    pass=$((pass + 1))
else
    echo "err/objc_class.m: errors on lines '$got', expected '$want'; warnings on '$gotw', expected '$wantw'; or other"
    echo "messages; or it wrote output: $msgs"
    fail=$((fail + 1))
fi
# oocc#117: test/oocc/err/objc_send.m must be refused, one error on each line marked ERR (super outside a method, a
# message with no ']', a keyword with no argument) and one warning on each line marked WARN (a selector no method
# declares, two declarations of a selector that disagree, a method a class-typed receiver's @interface lacks), and
# no other message (no error running on past its line), writing no output
want=$(grep -n 'ERR \*/' "$H/err/objc_send.m" | cut -d: -f1 | tr '\n' ' ')
wantw=$(grep -n 'WARN \*/' "$H/err/objc_send.m" | cut -d: -f1 | tr '\n' ' ')
msgs=$("$BIN/cc65" $INC -o "$W/err-objc_send.s" "$H/err/objc_send.m" 2>&1 || true)
got=$(echo "$msgs" | sed -n 's/.*err\/objc_send\.m:\([0-9]*\): Error: .*/\1/p' | sort -n | tr '\n' ' ')
gotw=$(echo "$msgs" | sed -n 's/.*err\/objc_send\.m:\([0-9]*\): Warning: .*/\1/p' | sort -n | tr '\n' ' ')
if [ -n "$want" ] && [ "$want" = "$got" ] && [ "$wantw" = "$gotw" ] && [ ! -e "$W/err-objc_send.s" ] &&
    echo "$msgs" | grep -q "^$(echo "$want" | wc -w | tr -d ' ') errors and $(echo "$wantw" | wc -w | tr -d ' ') warnings generated"; then
    pass=$((pass + 1))
else
    echo "err/objc_send.m: errors on lines '$got', expected '$want'; warnings on '$gotw', expected '$wantw'; or other"
    echo "messages; or it wrote output: $msgs"
    fail=$((fail + 1))
fi
# oocc#187: test/oocc/err/objc_proto.m must be refused, one error on each line marked ERR (@protocol (X) of a protocol
# not declared, adopting one not declared, a protocol defined twice, a category of a class with no @interface, a
# category's @implementation with no @interface of it, a category implemented twice, a category's method no @interface
# declares; R246: declarations that disagree, protocols on a class's name with no pointer, a protocol adopted whose
# definition isn't seen, a protocol adopting itself, instance variables in a category or a protocol, protocols on a
# type neither id nor a class's) and one warning on each marked WARN (a send to id<P> or Foo<P> * that neither has, a
# required method an @implementation doesn't define, none for one a category declares), and no other message, writing
# no output
want=$(grep -n 'ERR \*/' "$H/err/objc_proto.m" | cut -d: -f1 | tr '\n' ' ')
wantw=$(grep -n 'WARN \*/' "$H/err/objc_proto.m" | cut -d: -f1 | tr '\n' ' ')
msgs=$("$BIN/cc65" $INC -o "$W/err-objc_proto.s" "$H/err/objc_proto.m" 2>&1 || true)
got=$(echo "$msgs" | sed -n 's/.*err\/objc_proto\.m:\([0-9]*\): Error: .*/\1/p' | sort -n | tr '\n' ' ')
gotw=$(echo "$msgs" | sed -n 's/.*err\/objc_proto\.m:\([0-9]*\): Warning: .*/\1/p' | sort -n | tr '\n' ' ')
if [ -n "$want" ] && [ "$want" = "$got" ] && [ "$wantw" = "$gotw" ] && [ ! -e "$W/err-objc_proto.s" ] &&
    echo "$msgs" | grep -q "^$(echo "$want" | wc -w | tr -d ' ') errors and $(echo "$wantw" | wc -w | tr -d ' ') warnings generated"; then
    pass=$((pass + 1))
else
    echo "err/objc_proto.m: errors on lines '$got', expected '$want'; warnings on '$gotw', expected '$wantw'; or other"
    echo "messages; or it wrote output: $msgs"
    fail=$((fail + 1))
fi
# oocc#122: test/oocc/err/desig.c must be refused, one error on each line marked ERR (a designator naming no element
# or member, a file-scope compound literal not constant) and no other message, writing no output
want=$(grep -n 'ERR \*/' "$H/err/desig.c" | cut -d: -f1 | tr '\n' ' ')
msgs=$("$BIN/cc65" -o "$W/err-desig.s" "$H/err/desig.c" 2>&1 || true)
got=$(echo "$msgs" | sed -n 's/.*err\/desig\.c:\([0-9]*\): Error: .*/\1/p' | tr '\n' ' ')
if [ -n "$want" ] && [ "$want" = "$got" ] && [ ! -e "$W/err-desig.s" ] &&
    echo "$msgs" | grep -q "^$(echo "$want" | wc -w | tr -d ' ') errors and 0 warnings generated"; then
    pass=$((pass + 1))
else
    echo "err/desig.c: errors on lines '$got', expected '$want'; or other messages; or it wrote output: $msgs"
    fail=$((fail + 1))
fi
# oocc#122 (review R122-2): test/oocc/err/initfloat.c's floating-point initializer must still stop the compiler, on
# the line marked ERR, with "Floating point type is currently unsupported", writing no output (held in the
# initializer's image, it was written as zeros)
want=$(grep -n 'ERR \*/' "$H/err/initfloat.c" | cut -d: -f1)
msgs=$("$BIN/cc65" -o "$W/err-initfloat.s" "$H/err/initfloat.c" 2>&1) && msgs="compiled: $msgs"
if [ -n "$want" ] && [ ! -e "$W/err-initfloat.s" ] &&
    [ "$msgs" = "$H/err/initfloat.c:$want: Fatal: Floating point type is currently unsupported" ]; then
    pass=$((pass + 1))
else
    echo "err/initfloat.c: expected only the fatal error on line $want, got: $msgs"
    fail=$((fail + 1))
fi
# oocc#122: designators and compound literals are C99's: test/oocc/err/desigc89.c, under --standard c89, one error
# on each line marked ERR and no other; under --standard c99 and the default, no message
want=$(grep -n 'ERR \*/' "$H/err/desigc89.c" | cut -d: -f1 | tr '\n' ' ')
msgs=$("$BIN/cc65" --standard c89 -o "$W/err-desigc89.s" "$H/err/desigc89.c" 2>&1 || true)
got=$(echo "$msgs" | sed -n "s/.*desigc89\.c:\([0-9]*\): Error: \(Designated initializers\|Compound literals\) are C99, not C89\$/\1/p" |
    tr '\n' ' ')
if [ -n "$want" ] && [ "$want" = "$got" ] && [ ! -e "$W/err-desigc89.s" ] &&
    echo "$msgs" | grep -q "^$(echo "$want" | wc -w | tr -d ' ') errors and 0 warnings generated" &&
    ok=$("$BIN/cc65" --standard c99 -o "$W/desig99.s" "$H/err/desigc89.c" 2>&1) && [ -z "$ok" ] &&
    ok=$("$BIN/cc65" -o "$W/desigcc.s" "$H/err/desigc89.c" 2>&1) && [ -z "$ok" ]; then
    pass=$((pass + 1))
else
    echo "err/desigc89.c: under c89, errors on lines '$got', expected '$want', or other messages: $msgs;" \
        "or c99 or the default gave a message: $ok"
    fail=$((fail + 1))
fi
"$BIN/ca65" -o "$W/calls.o" "$H/abi/calls.s"
"$BIN/ld65" -C "$H/abi/calls.cfg" -o "$W/calls.bin" "$W/calls.o"
set +e
"$RUN816" -x 10000000 "$W/calls.bin" >/dev/null 2>&1
rc=$?
set -e
if [ "$rc" -eq 42 ]; then pass=$((pass + 1)); else echo "abi/calls.s: exit $rc, expected 42"; fail=$((fail + 1)); fi
# HelperReads's names are the helpers rt816.s and rt816ll.s (oocc#123) export; but their -muldiv builds' own marks and
# check (oocc#293: __oocc_muldiv, __oocc_muldiv_ll, _oocc_muldiv_check), which no compiled code calls
names=$(echo "$table" | cut -d' ' -f1 | sort | tr '\n' ' ')
exports=$(sed -n 's/^ *\.export  *//p' "$H/../../libsrc/rt816.s" "$H/../../libsrc/rt816ll.s" | tr ',' '\n' |
    tr -d ' \t' | grep -v '^_*oocc_muldiv' | sort | tr '\n' ' ')
if [ -n "$table" ] && [ "$names" = "$exports" ]; then
    pass=$((pass + 1))
else
    echo "HelperReads names '$names', rt816.s and rt816ll.s export '$exports'"
    fail=$((fail + 1))
fi
# lda GXA, lda GXA ,y, lda GXB, lda GXB ,y (2.19's, measured by oodos), lda #ADD(1, 2), lda #K, NOP2
printf 'MEMORY { M: start = $1000, size = $100, file = %%O; }\nSEGMENTS { CODE: load = M, type = ro; }\n' >"$W/raw.cfg"
got=$("$BIN/ca65" -o "$W/emptydef.o" "$H/asm/emptydef.s" 2>&1 &&
    "$BIN/ld65" -C "$W/raw.cfg" -o "$W/emptydef.bin" "$W/emptydef.o" 2>&1 && od -An -tx1 "$W/emptydef.bin" | tr -d '\n') || true
# shellcheck disable=SC2086 # od's spacing, split away
if [ "$(echo $got)" = "a7 10 b7 10 b2 10 b1 10 a9 03 a9 05 ea ea" ]; then
    pass=$((pass + 1))
else
    echo "asm/emptydef.s: '$got', not 2.19's bytes"
    fail=$((fail + 1))
fi
# test/oocc/err/fpcast.c must be refused, with the error on exactly the lines marked ERR
want=$(grep -n 'ERR \*/' "$H/err/fpcast.c" | cut -d: -f1 | tr '\n' ' ')
got=$("$BIN/cc65" $MODEL $OOCC_OPT -o "$W/fpcast.s" "$H/err/fpcast.c" 2>&1 |
    sed -n 's/.*fpcast\.c:\([0-9]*\): Error: Natively, a function pointer and a data pointer.*/\1/p' | tr '\n' ' ')
if [ -n "$want" ] && [ "$want" = "$got" ]; then
    pass=$((pass + 1))
else
    echo "err/fpcast.c: errors on lines '$got', expected '$want'"
    fail=$((fail + 1))
fi
# test/oocc/err/fpint.c must compile, warning on exactly the lines marked WARN (a function pointer narrowed)
want=$(grep -n 'WARN \*/' "$H/err/fpint.c" | cut -d: -f1 | tr '\n' ' ')
if got=$("$BIN/cc65" $MODEL $OOCC_OPT $INC -o "$W/fpint.s" "$H/err/fpint.c" 2>&1); then
    got=$(echo "$got" | sed -n 's/.*fpint\.c:\([0-9]*\): Warning: Natively, a function pointer is 24 bits.*/\1/p' |
        tr '\n' ' ')
    if [ -n "$want" ] && [ "$want" = "$got" ]; then
        pass=$((pass + 1))
    else
        echo "err/fpint.c: warnings on lines '$got', expected '$want'"
        fail=$((fail + 1))
    fi
else
    echo "err/fpint.c: didn't compile: $got"
    fail=$((fail + 1))
fi
# test/oocc/err/farerr.c (oocc 1.5, the __far qualifier: spec/abi-65816.md 9.10) must be refused in MEDIUM, whatever
# OOCC_MODEL says: one error on each line marked ERR, a far pointer made a near one without a cast or __far on an
# object, and no other message
want=$(grep -n 'ERR \*/' "$H/err/farerr.c" | cut -d: -f1 | tr '\n' ' ')
msgs=$("$BIN/cc65" --model medium $OOCC_OPT -o "$W/err-farerr.s" "$H/err/farerr.c" 2>&1 || true)
got=$(echo "$msgs" | sed -n "s/.*farerr\.c:\([0-9]*\): Error: \(A far pointer can't be made a near one without a cast: .*\|\('[a-z]*'\|A parameter\) is declared __far: __far qualifies only what a pointer points at, not an object\)\$/\1/p" |
    tr '\n' ' ')
if [ -n "$want" ] && [ "$want" = "$got" ] && [ ! -e "$W/err-farerr.s" ] &&
    [ "$(echo "$msgs" | wc -l | tr -d ' ')" -eq "$(($(echo "$want" | wc -w) + 1))" ] &&
    echo "$msgs" | grep -q "^$(echo "$want" | wc -w | tr -d ' ') errors and 0 warnings generated"; then
    pass=$((pass + 1))
else
    echo "err/farerr.c: errors on lines '$got', expected '$want'; or other messages; or it wrote output: $msgs"
    fail=$((fail + 1))
fi
# test/oocc/err/farwarn.c must compile in MEDIUM, warning on exactly the lines marked WARN (a far pointer cast to a
# near one, or to an integer narrower than 24 bits) and nothing else
want=$(grep -n 'WARN \*/' "$H/err/farwarn.c" | cut -d: -f1 | tr '\n' ' ')
if got=$("$BIN/cc65" --model medium $OOCC_OPT -o "$W/farwarn.s" "$H/err/farwarn.c" 2>&1); then
    n=$(echo "$got" | grep -c .)
    got=$(echo "$got" | sed -n "s/.*farwarn\.c:\([0-9]*\): Warning: \(Casting to near '.*' from far '.*' loses the bank\|A far pointer is 24 bits: converting it to '.*' loses its bank\)\$/\1/p" |
        tr '\n' ' ')
    if [ -n "$want" ] && [ "$want" = "$got" ] && [ "$n" -eq "$(echo "$want" | wc -w)" ]; then
        pass=$((pass + 1))
    else
        echo "err/farwarn.c: warnings on lines '$got', expected '$want', or other messages"
        fail=$((fail + 1))
    fi
else
    echo "err/farwarn.c: didn't compile: $got"
    fail=$((fail + 1))
fi
# test/oocc/err/c99goto.c (oocc 1.5, declarations after statements) must compile, warning of a jump into an
# initialisation from exactly the lines marked WARN (the warning names the goto's line)
want=$(grep -n 'WARN \*/' "$H/err/c99goto.c" | cut -d: -f1 | tr '\n' ' ')
if got=$("$BIN/cc65" $MODEL $OOCC_OPT $INC -o "$W/c99goto.s" "$H/err/c99goto.c" 2>&1); then
    got=$(echo "$got" | sed -n 's/.*c99goto\.c:[0-9]*: Warning: Goto at line \([0-9]*\) to label .* jumps into a block.*/\1/p' |
        tr '\n' ' ')
    if [ -n "$want" ] && [ "$want" = "$got" ]; then
        pass=$((pass + 1))
    else
        echo "err/c99goto.c: warnings on lines '$got', expected '$want'"
        fail=$((fail + 1))
    fi
else
    echo "err/c99goto.c: didn't compile: $got"
    fail=$((fail + 1))
fi
# oocc#123: test/oocc/err/llerr.c must be refused, with an error on each line marked ERR and on no other (what long
# long refuses), and test/oocc/err/llwarn.c compile under --standard c89, warning on each line marked WARN and on no
# other (long long is C99's; LLONG_MIN / -1 folded, in code and in #if)
want=$(grep -n 'ERR \*/' "$H/err/llerr.c" | cut -d: -f1 | tr '\n' ' ')
got=$("$BIN/cc65" $MODEL $OOCC_OPT -o "$W/llerr.s" "$H/err/llerr.c" 2>&1 |
    sed -n 's/.*llerr\.c:\([0-9]*\): Error: .*/\1/p' | sort -un | tr '\n' ' ')
if [ -n "$want" ] && [ "$want" = "$got" ]; then
    pass=$((pass + 1))
else
    echo "err/llerr.c: errors on lines '$got', expected '$want'"
    fail=$((fail + 1))
fi
want=$(grep -n 'WARN \*/' "$H/err/llwarn.c" | cut -d: -f1 | tr '\n' ' ')
if got=$("$BIN/cc65" $MODEL $OOCC_OPT --standard c89 -o "$W/llwarn.s" "$H/err/llwarn.c" 2>&1); then
    got=$(echo "$got" | sed -n 's/.*llwarn\.c:\([0-9]*\): Warning: .*/\1/p' | sort -un | tr '\n' ' ')
    if [ -n "$want" ] && [ "$want" = "$got" ]; then
        pass=$((pass + 1))
    else
        echo "err/llwarn.c: warnings on lines '$got', expected '$want'"
        fail=$((fail + 1))
    fi
else
    echo "err/llwarn.c: didn't compile: $got"
    fail=$((fail + 1))
fi
# oocc#216: test/oocc/err/llfmt.c must compile, warning on each line marked WARN and on no other (the format check's
# ll and j)
want=$(grep -n 'WARN \*/' "$H/err/llfmt.c" | cut -d: -f1 | tr '\n' ' ')
if got=$("$BIN/cc65" $MODEL $OOCC_OPT $INC -o "$W/llfmt.s" "$H/err/llfmt.c" 2>&1); then
    got=$(echo "$got" | sed -n 's/.*llfmt\.c:\([0-9]*\): Warning: .*/\1/p' | sort -un | tr '\n' ' ')
    if [ -n "$want" ] && [ "$want" = "$got" ]; then
        pass=$((pass + 1))
    else
        echo "err/llfmt.c: warnings on lines '$got', expected '$want'"
        fail=$((fail + 1))
    fi
else
    echo "err/llfmt.c: didn't compile: $got"
    fail=$((fail + 1))
fi
# oocc#219: test/oocc/err/hhfmt.c must compile, warning on each line marked WARN and on no other (the format check's
# hh: a char, a signed char, a short or an int is right; a long isn't)
want=$(grep -n 'WARN \*/' "$H/err/hhfmt.c" | cut -d: -f1 | tr '\n' ' ')
if got=$("$BIN/cc65" $MODEL $OOCC_OPT $INC -o "$W/hhfmt.s" "$H/err/hhfmt.c" 2>&1); then
    got=$(echo "$got" | sed -n 's/.*hhfmt\.c:\([0-9]*\): Warning: .*/\1/p' | sort -un | tr '\n' ' ')
    if [ -n "$want" ] && [ "$want" = "$got" ]; then
        pass=$((pass + 1))
    else
        echo "err/hhfmt.c: warnings on lines '$got', expected '$want'"
        fail=$((fail + 1))
    fi
else
    echo "err/hhfmt.c: didn't compile: $got"
    fail=$((fail + 1))
fi
# oocc#233: test/oocc/err/nfmt.c must compile, warning on each line marked WARN and on no other (the format check's
# %n: a pointer to the type its size writes; another pointer, or no pointer, isn't)
want=$(grep -n 'WARN \*/' "$H/err/nfmt.c" | cut -d: -f1 | tr '\n' ' ')
if got=$("$BIN/cc65" $MODEL $OOCC_OPT $INC -o "$W/nfmt.s" "$H/err/nfmt.c" 2>&1); then
    got=$(echo "$got" | sed -n 's/.*nfmt\.c:\([0-9]*\): Warning: .*/\1/p' | sort -un | tr '\n' ' ')
    if [ -n "$want" ] && [ "$want" = "$got" ]; then
        pass=$((pass + 1))
    else
        echo "err/nfmt.c: warnings on lines '$got', expected '$want'"
        fail=$((fail + 1))
    fi
else
    echo "err/nfmt.c: didn't compile: $got"
    fail=$((fail + 1))
fi
# oocc#216 (review R216-1): each header the library gives, include/*.h and include/sys/*.h, included alone by a C89
# program and compiled by -t oodos under --standard c89 --warnings-as-errors, in either model, with no -I (the
# compiler's own include folder, a system header's): it must compile. Its 64-bit parts, declared in every mode, gave
# C89's long long warning, and a C89 program that included <string.h> no longer built
mkdir "$W/c89h"
hbad=
for h in "$H"/../../include/*.h "$H"/../../include/sys/*.h; do
    n=${h#"$H"/../../include/}
    printf '#include <%s>\nint main (void) { return 0; }\n' "$n" >"$W/c89h/h.c"
    for m in "" "--model large"; do
        # shellcheck disable=SC2086 # options are words
        "$BIN/cc65" -t oodos $m --standard c89 --warnings-as-errors -o "$W/c89h/h.s" "$W/c89h/h.c" \
            >"$W/c89h/h.log" 2>&1 || hbad="$hbad $n${m:+ (large)}: $(head -1 "$W/c89h/h.log");"
    done
done
if [ -z "$hbad" ]; then
    pass=$((pass + 1))
else
    echo "the headers under --standard c89 --warnings-as-errors:$hbad"
    fail=$((fail + 1))
fi
# test/oocc/err/bigfunc.c (the code split, plans/code-split.md) must be refused, its function larger than the code
# bank limit named on the line marked ERR, counted in cc65's summary, and nothing written; with --code-bank-limit 0
# (no split) it compiles
want=$(grep -n 'ERR \*/' "$H/err/bigfunc.c" | cut -d: -f1 | tr '\n' ' ')
msgs=$("$BIN/cc65" $MODEL $OOCC_OPT -o "$W/bigfunc.s" "$H/err/bigfunc.c" 2>&1 || true)
got=$(echo "$msgs" | sed -n "s/.*bigfunc\.c:\([0-9]*\): Error: Function 'big' has up to [0-9]* bytes of code, more than the code bank limit.*/\1/p" |
    tr '\n' ' ')
if [ -n "$want" ] && [ "$want" = "$got" ] && [ ! -e "$W/bigfunc.s" ] &&
    echo "$msgs" | grep -q '^1 errors and [0-9]* warnings generated' &&
    "$BIN/cc65" $MODEL $OOCC_OPT --code-bank-limit 0 -o "$W/bigfunc0.s" "$H/err/bigfunc.c"; then
    pass=$((pass + 1))
else
    echo "err/bigfunc.c: errors on lines '$got', expected '$want'; or no summary; or it wrote output; or it didn't" \
        "compile unsplit"
    fail=$((fail + 1))
fi
# test/oocc/err/structrv.c (struct rvalues, N4 (b)) must be refused, one error on each line marked ERR (a store to, or
# the address of, a member of a struct that is no lvalue) and none elsewhere, each one of cc65's messages for an
# rvalue, counted in the summary; test/oocc/err/structrvok.c, the same members read, must compile with no message
want=$(grep -n 'ERR \*/' "$H/err/structrv.c" | cut -d: -f1 | tr '\n' ' ')
msgs=$("$BIN/cc65" $MODEL $OOCC_OPT -o "$W/err-structrv.s" "$H/err/structrv.c" 2>&1 || true)
got=$(echo "$msgs" | sed -n 's/.*structrv\.c:\([0-9]*\): Error: \(Assignment to rvalue\|Invalid lvalue in assignment\|Invalid lvalue\|Illegal address\)$/\1/p' |
    tr '\n' ' ')
if [ -n "$want" ] && [ "$want" = "$got" ] && [ ! -e "$W/err-structrv.s" ] &&
    echo "$msgs" | grep -q "^$(echo "$want" | wc -w | tr -d ' ') errors and 0 warnings generated" &&
    ok=$("$BIN/cc65" $MODEL $OOCC_OPT -o "$W/err-structrvok.s" "$H/err/structrvok.c" 2>&1) && [ -z "$ok" ]; then
    pass=$((pass + 1))
else
    echo "err/structrv.c: errors on lines '$got', expected '$want'; or other messages; or it wrote output; or" \
        "structrvok.c didn't compile cleanly: $ok"
    fail=$((fail + 1))
fi
# test/oocc/err/rvaddr.c (plans/rvalue-addr.md, H4-H6) must be refused the same way, one error on each line marked
# ERR (a struct that is no lvalue assigned to, sizeof of a bit-field of one, & of an array member of one, a comma's
# result used as an lvalue) and no other message, no internal error among them; rvaddrok.c, read, must compile
want=$(grep -n 'ERR \*/' "$H/err/rvaddr.c" | cut -d: -f1 | tr '\n' ' ')
msgs=$("$BIN/cc65" $MODEL $OOCC_OPT -o "$W/err-rvaddr.s" "$H/err/rvaddr.c" 2>&1 || true)
got=$(echo "$msgs" | sed -n "s/.*rvaddr\.c:\([0-9]*\): Error: \(Assignment to rvalue\|Invalid lvalue in assignment\|Invalid lvalue\|Illegal address\|Cannot apply 'sizeof' to bit-field\)\$/\1/p" |
    tr '\n' ' ')
if [ -n "$want" ] && [ "$want" = "$got" ] && [ ! -e "$W/err-rvaddr.s" ] &&
    [ "$(echo "$msgs" | wc -l | tr -d ' ')" -eq "$(($(echo "$want" | wc -w) + 1))" ] &&
    echo "$msgs" | grep -q "^$(echo "$want" | wc -w | tr -d ' ') errors and 0 warnings generated" &&
    ok=$("$BIN/cc65" $MODEL $OOCC_OPT -o "$W/err-rvaddrok.s" "$H/err/rvaddrok.c" 2>&1) && [ -z "$ok" ]; then
    pass=$((pass + 1))
else
    echo "err/rvaddr.c: errors on lines '$got', expected '$want'; or other messages; or it wrote output; or" \
        "rvaddrok.c didn't compile cleanly: $ok"
    fail=$((fail + 1))
fi
# oocc#244: test/oocc/err/structcopy.c must be refused, one error on each line marked ERR (a struct copied from a
# value that is no struct and has no address: an assignment's right side, an argument) and no other message, no
# internal error among them
want=$(grep -n 'ERR \*/' "$H/err/structcopy.c" | cut -d: -f1 | tr '\n' ' ')
msgs=$("$BIN/cc65" $MODEL $OOCC_OPT -o "$W/err-structcopy.s" "$H/err/structcopy.c" 2>&1 || true)
got=$(echo "$msgs" | sed -n "s/.*structcopy\.c:\([0-9]*\): Error: \(Incompatible types in assignment to 'struct pt' from 'int'\|Converting to 'struct pt' from 'int'\)\$/\1/p" |
    tr '\n' ' ')
if [ -n "$want" ] && [ "$want" = "$got" ] && [ ! -e "$W/err-structcopy.s" ] &&
    [ "$(echo "$msgs" | wc -l | tr -d ' ')" -eq "$(($(echo "$want" | wc -w) + 1))" ] &&
    echo "$msgs" | grep -q "^$(echo "$want" | wc -w | tr -d ' ') errors and 0 warnings generated"; then
    pass=$((pass + 1))
else
    echo "err/structcopy.c: errors on lines '$got', expected '$want'; or other messages; or it wrote output: $msgs"
    fail=$((fail + 1))
fi
# test/oocc/err/regaddr.c (plans/clean-fork.md, unit 3's review U3R-3) must be refused: "Cannot take the address of
# a register variable" on each line marked ERR (the address of an object declared register, or of a part of one, or
# its array becoming a pointer), and no other message
want=$(grep -n 'ERR \*/' "$H/err/regaddr.c" | cut -d: -f1 | tr '\n' ' ')
msgs=$("$BIN/cc65" $MODEL $OOCC_OPT -o "$W/err-regaddr.s" "$H/err/regaddr.c" 2>&1 || true)
got=$(echo "$msgs" | sed -n "s/.*regaddr\.c:\([0-9]*\): Error: Cannot take the address of a register variable\$/\1/p" |
    tr '\n' ' ')
if [ -n "$want" ] && [ "$want" = "$got" ] && [ ! -e "$W/err-regaddr.s" ] &&
    [ "$(echo "$msgs" | wc -l | tr -d ' ')" -eq "$(($(echo "$want" | wc -w) + 1))" ] &&
    echo "$msgs" | grep -q "^$(echo "$want" | wc -w | tr -d ' ') errors and 0 warnings generated"; then
    pass=$((pass + 1))
else
    echo "err/regaddr.c: errors on lines '$got', expected '$want'; or other messages; or it wrote output: $msgs"
    fail=$((fail + 1))
fi
# test/oocc/err/unusedset.c (plans/unused-warn.md) must compile, "Variable 'NAME' is set but never read" given for
# exactly the names each line marks WARN, and WARN-EOF's at the end of the file, and no other message; with -W
# -unused-set-var none; unusedsetok.c, what is read or stays silent, must compile with no message. (Its check that a
# 6502 compile gave none went with the 6502 back end: plans/clean-fork.md, unit 3, the owner's answer 1)
f=$H/err/unusedset.c
eof=$(($(wc -l <"$f") + 1))
want=$(awk -v eof="$eof" '{ n = split($0, w, " "); for (i = 1; i <= n; i++) {
        if (w[i] == "WARN" && w[i - 1] == "/*") { for (j = i + 1; j <= n && w[j] != "*/"; j++) print NR, w[j] }
        if (w[i] == "WARN-EOF" && w[i - 1] == "/*") { for (j = i + 1; j <= n && w[j] != "*/"; j++) print eof, w[j] } } }' "$f" | sort)
if msgs=$("$BIN/cc65" $MODEL $OOCC_OPT -o "$W/unusedset.s" "$f" 2>&1); then
    got=$(echo "$msgs" | sed -n "s/^.*unusedset\.c:\([0-9]*\): Warning: Variable '\([^']*\)' is set but never read\$/\1 \2/p" |
        sort)
    off=$("$BIN/cc65" $MODEL $OOCC_OPT -W -unused-set-var -o "$W/unusedset0.s" "$f" 2>&1) || off="failed: $off"
    ok=$("$BIN/cc65" $MODEL $OOCC_OPT -o "$W/unusedsetok.s" "$H/err/unusedsetok.c" 2>&1) ||
        ok="failed: $ok"
    if [ -n "$want" ] && [ "$want" = "$got" ] &&
        [ "$(echo "$msgs" | wc -l | tr -d ' ')" -eq "$(echo "$want" | wc -l | tr -d ' ')" ] &&
        [ -z "$off" ] && [ -z "$ok" ]; then
        pass=$((pass + 1))
    else
        echo "err/unusedset.c: warned '$(echo "$got" | tr '\n' ',')', expected '$(echo "$want" | tr '\n' ',')';" \
            "all its messages: $msgs; with -W -unused-set-var: $off; unusedsetok.c: $ok"
        fail=$((fail + 1))
    fi
else
    echo "err/unusedset.c: didn't compile: $msgs"
    fail=$((fail + 1))
fi
# test/oocc/err/port32.c (oocc#120, the work packet's t.c) must compile with -W +port32, warning on exactly the lines
# it marks WARN and nothing else; without -W +port32, on those marked "WARN default" alone (format and the range's
# comparison are on by default); with --warnings-as-errors as well, be refused with an error on each WARN line. Its
# look-alikes that are safe, test/oocc/err/port32ok.c, must compile with -W +port32 and no message.
lines() { sed -n "s/^.*port32\.c:\([0-9]*\): $1: .*/\1/p" | sort -un | tr '\n' ' '; }
want=$(grep -n 'WARN' "$H/err/port32.c" | sed -n 's/^\([0-9]*\):.*\/\* WARN.*/\1/p' | tr '\n' ' ')
wantdef=$(grep -n 'WARN default \*/' "$H/err/port32.c" | cut -d: -f1 | tr '\n' ' ')
msgs=$("$BIN/cc65" $MODEL $OOCC_OPT $INC -W +port32 -o "$W/port32.s" "$H/err/port32.c" 2>&1) || msgs="failed: $msgs"
def=$("$BIN/cc65" $MODEL $OOCC_OPT $INC -o "$W/port32d.s" "$H/err/port32.c" 2>&1) || def="failed: $def"
errs=$("$BIN/cc65" $MODEL $OOCC_OPT $INC -W +port32 --warnings-as-errors -o "$W/port32e.s" "$H/err/port32.c" 2>&1) &&
    errs="compiled: $errs"
ok=$("$BIN/cc65" $MODEL $OOCC_OPT $INC -W +port32 -o "$W/port32ok.s" "$H/err/port32ok.c" 2>&1) || ok="failed: $ok"
if [ -n "$want" ] && [ "$(echo "$msgs" | lines Warning)" = "$want" ] &&
    [ -z "$(echo "$msgs" | grep -v 'port32\.c:[0-9]*: Warning: ')" ] &&
    [ -n "$wantdef" ] && [ "$(echo "$def" | lines Warning)" = "$wantdef" ] &&
    [ -z "$(echo "$def" | grep -v 'port32\.c:[0-9]*: Warning: ')" ] &&
    [ "$(echo "$errs" | lines Error)" = "$want" ] && [ -z "$ok" ]; then
    pass=$((pass + 1))
else
    echo "err/port32.c: expected warnings on '$want' (by default '$wantdef'); with -W +port32: $msgs;" \
        "by default: $def; with --warnings-as-errors: $errs; port32ok.c: $ok"
    fail=$((fail + 1))
fi
# test/oocc/err/port32byte.c (oocc#175: a wider value into a one-byte enum) must compile with -W +port32, warning on
# exactly the lines it marks WARN, once each and of 8 bits, and nothing else; with no option, and with --int-enums as
# well (every enum an int), with no message. Its look-alikes that are safe, test/oocc/err/port32byteok.c, must compile
# with -W +port32 and none.
want=$(grep -n '/\* WARN \*/' "$H/err/port32byte.c" | cut -d: -f1 | tr '\n' ' ')
msgs=$("$BIN/cc65" $MODEL $OOCC_OPT $INC -W +port32 -o "$W/port32b.s" "$H/err/port32byte.c" 2>&1) || msgs="failed: $msgs"
def=$("$BIN/cc65" $MODEL $OOCC_OPT $INC -o "$W/port32bd.s" "$H/err/port32byte.c" 2>&1) || def="failed: $def"
ie=$("$BIN/cc65" $MODEL $OOCC_OPT $INC -W +port32 --int-enums -o "$W/port32bi.s" "$H/err/port32byte.c" 2>&1) ||
    ie="failed: $ie"
ok=$("$BIN/cc65" $MODEL $OOCC_OPT $INC -W +port32 -o "$W/port32bok.s" "$H/err/port32byteok.c" 2>&1) || ok="failed: $ok"
got=$(echo "$msgs" | sed -n "s/^.*port32byte\\.c:\\([0-9]*\\): Warning: .*8-bit '.*/\\1/p" | sort -n | tr '\n' ' ')
if [ -n "$want" ] && [ "$got" = "$want" ] &&
    [ -z "$(echo "$msgs" | grep -v 'port32byte\.c:[0-9]*: Warning: ')" ] &&
    [ -z "$def" ] && [ -z "$ie" ] && [ -z "$ok" ]; then
    pass=$((pass + 1))
else
    echo "err/port32byte.c: expected warnings on '$want', got '$got': $msgs; by default: $def; with --int-enums: $ie;" \
        "port32byteok.c: $ok"
    fail=$((fail + 1))
fi
# test/oocc/err/port32ll.c (oocc#211: arithmetic in 16 or 32 bits stored into a long long, a long long stored into a
# narrower integer) must compile with -W +port32, warning on exactly the lines it marks WARN, once each, and nothing
# else (its safe look-alikes are in the same file); with no option, with no message.
want=$(grep -n '/\* WARN \*/' "$H/err/port32ll.c" | cut -d: -f1 | tr '\n' ' ')
msgs=$("$BIN/cc65" $MODEL $OOCC_OPT $INC -W +port32 -o "$W/port32ll.s" "$H/err/port32ll.c" 2>&1) || msgs="failed: $msgs"
def=$("$BIN/cc65" $MODEL $OOCC_OPT $INC -o "$W/port32lld.s" "$H/err/port32ll.c" 2>&1) || def="failed: $def"
got=$(echo "$msgs" | sed -n 's/^.*port32ll\.c:\([0-9]*\): Warning: .*/\1/p' | sort -n | tr '\n' ' ')
if [ -n "$want" ] && [ "$got" = "$want" ] &&
    [ -z "$(echo "$msgs" | grep -v 'port32ll\.c:[0-9]*: Warning: ')" ] && [ -z "$def" ]; then
    pass=$((pass + 1))
else
    echo "err/port32ll.c: expected warnings on '$want', got '$got': $msgs; by default: $def"
    fail=$((fail + 1))
fi
# test/oocc/err/intenums.c (oocc#173) must compile with --int-enums, warning that an enum keeps its type on exactly the
# lines it marks WARN (each enum's constant farthest outside int's range), naming the tag where there is one, and with
# no other message; without --int-enums, and with -W -int-enums, with no message at all
want=$(grep -n 'WARN \*/' "$H/err/intenums.c" | cut -d: -f1 | tr '\n' ' ')
msgs=$("$BIN/cc65" $MODEL $OOCC_OPT --int-enums -o "$W/intenumserr.s" "$H/err/intenums.c" 2>&1) || msgs="failed: $msgs"
def=$("$BIN/cc65" $MODEL $OOCC_OPT -o "$W/intenumsdef.s" "$H/err/intenums.c" 2>&1) || def="failed: $def"
off=$("$BIN/cc65" $MODEL $OOCC_OPT --int-enums -W -int-enums -o "$W/intenumsoff.s" "$H/err/intenums.c" 2>&1) ||
    off="failed: $off"
got=$(echo "$msgs" |
    sed -n "s/^.*intenums\.c:\([0-9]*\): Warning: --int-enums: an enumerator is outside the range of 'int', .*/\1/p" |
    tr '\n' ' ')
if [ -n "$want" ] && [ "$got" = "$want" ] && [ "$(echo "$msgs" | wc -l | tr -d ' ')" -eq "$(echo "$want" | wc -w)" ] &&
    echo "$msgs" | grep -q "intenums\.c:12: .*so the type of 'enum spread' is 'unsigned long'\$" &&
    echo "$msgs" | grep -q "so this enum's type is 'unsigned int'\$" && [ -z "$def" ] && [ -z "$off" ]; then
    pass=$((pass + 1))
else
    echo "err/intenums.c: with --int-enums, warnings on '$got', expected '$want': $msgs; without it: $def;" \
        "with -W -int-enums: $off"
    fail=$((fail + 1))
fi
# The model options (spec/abi-65816.md 9.1). refused OPTIONS MESSAGE: cc65 OPTIONS stops at once with MESSAGE alone,
# and writes nothing
refused() {
    rm -f "$W/refused.s"
    # (a's words split here as sh splits them)
    # shellcheck disable=SC2086 # options are words
    if msg=$("$BIN/cc65" $OOCC_OPT $1 -o "$W/refused.s" "$H/c/ret42.c" 2>&1); then
        echo "cc65 $1: compiled, expected an error"
        fail=$((fail + 1))
    elif [ "$msg" != "$2" ] || [ -e "$W/refused.s" ]; then
        echo "cc65 $1: refused, but not as expected: $msg"
        fail=$((fail + 1))
    else
        pass=$((pass + 1))
    fi
}
# -t oodos is LARGE: --model medium with it, before or after, is refused
for a in "-t oodos --model medium" "--model medium -t oodos"; do
    refused "$a" "cc65: -t oodos is the LARGE model: --model medium can't be used with it"
done
# SMALL isn't built yet; a model that isn't one
refused "--model small" "cc65: --model small: SMALL is not built: oocc 1.5 unit 6 (--model medium or large)"
refused "--model huge" "cc65: Invalid argument for --model: 'huge' (small, medium or large)"
# model OPTIONS: the marker cc65 OPTIONS imports, and the model macro it defines; nothing on stderr
model() {
    # shellcheck disable=SC2086 # options are words
    printf '#ifdef __OOCC_MEDIUM__\nint medium;\n#endif\n#ifdef __OOCC_LARGE__\nint large;\n#endif\n' >"$W/model.c" &&
        "$BIN/cc65" $OOCC_OPT $1 -o "$W/model.s" "$W/model.c" 2>"$W/model.err" && [ ! -s "$W/model.err" ] &&
        echo "$(sed -n 's/^[[:space:]]*\.forceimport[[:space:]]*__oocc_model_\([a-z0-9]*\).*/\1/p' "$W/model.s")" \
            "$(grep -o '^_\(medium\|large\)' "$W/model.s" | tr -d _ | tr '\n' ' ')"
}
# the default: MEDIUM with no target, LARGE with -t oodos; and --model's choice, either way
for c in ":medium medium " "-t oodos:large large " "--model medium:medium medium " "--model large:large large " \
    "--model large --model medium:medium medium " "-t oodos --model large:large large "; do
    got=$(model "${c%%:*}" || echo "failed: $(cat "$W/model.err")")
    if [ "$got" = "${c#*:}" ]; then
        pass=$((pass + 1))
    else
        echo "cc65 ${c%%:*}: the marker and macro '$got', expected '${c#*:}'"
        fail=$((fail + 1))
    fi
done
# --data-model, removed in 1.6: cc65 and cl65 refuse it, naming the --model to use, and write nothing
gone="--data-model was removed in oocc 1.6: use --model"
for m in "small:$gone medium (--data-model small was MEDIUM)" "large:$gone large" "medium:$gone (medium or large)"; do
    o=${m%%:*} want=${m#*:}
    refused "--data-model $o" "cc65: $want"
    rm -f "$W/cl65old.s"
    # shellcheck disable=SC2086 # options are words
    if msg=$("$BIN/cl65" $OOCC_OPT --data-model "$o" -S -o "$W/cl65old.s" "$H/c/ret42.c" 2>&1); then
        echo "cl65 --data-model $o: compiled, expected an error"
        fail=$((fail + 1))
    elif [ "$msg" != "cl65: $want" ] || [ -e "$W/cl65old.s" ]; then
        echo "cl65 --data-model $o: refused, but not as expected: $msg"
        fail=$((fail + 1))
    else
        pass=$((pass + 1))
    fi
done
# cl65 passes --model to the compiler: its output is cc65's, and nothing on stderr
for n in medium large; do
    # shellcheck disable=SC2086 # options are words
    "$BIN/cc65" $OOCC_OPT --model "$n" -o "$W/new.s" "$H/c/ret42.c"
    # shellcheck disable=SC2086 # options are words
    "$BIN/cl65" $OOCC_OPT --model "$n" -S -o "$W/cl65new.s" "$H/c/ret42.c" 2>"$W/cl65new.err" || true
    if ! cmp -s "$W/cl65new.s" "$W/new.s" || [ -s "$W/cl65new.err" ]; then
        echo "cl65 --model $n: $(cat "$W/cl65new.err"), expected cc65 --model $n's output"
        fail=$((fail + 1))
    else
        pass=$((pass + 1))
    fi
done
# --opt-off (oocc#128): cc65's --opt-off=Inline and --opt-off Inline, and cl65's, give what OOCC_OPT_OFF=Inline
# gives; and that output isn't -O's with every step on, so the step was really turned off
optoff() {
    out=$1; shift
    # shellcheck disable=SC2086 # options are words
    env -u OOCC_OPT_OFF "$@" -O $MODEL $INC -o "$W/$out.s" "$H/c/inline.c" 2>"$W/$out.err"
}
if optoff on "$BIN/cc65" && optoff env env OOCC_OPT_OFF=Inline "$BIN/cc65" &&
        ! cmp -s "$W/on.s" "$W/env.s"; then
    for c in "cc65 --opt-off=Inline" "cc65 --opt-off Inline" "cl65 -S --opt-off=Inline" "cl65 -S --opt-off Inline"; do
        # shellcheck disable=SC2086 # options are words
        if optoff opt "$BIN/${c%% *}" ${c#* } && cmp -s "$W/opt.s" "$W/env.s"; then
            pass=$((pass + 1))
        else
            echo "$c: $(cat "$W/opt.err"), expected OOCC_OPT_OFF=Inline's output"
            fail=$((fail + 1))
        fi
    done
else
    echo "cc65 -O inline.c with OOCC_OPT_OFF=Inline and without: $(cat "$W/on.err" "$W/env.err" 2>/dev/null)," \
        "expected two outputs that differ"
    fail=$((fail + 1))
fi
# Each tool by a bare name PATH doesn't find (its own folder searched for on PATH, which looped for ever)
mkdir "$W/nopath"
bare() {
    python3 -I -c 'import subprocess, sys
try:
    sys.exit(subprocess.run(sys.argv[3:], executable=sys.argv[2], env={"PATH": sys.argv[1]}, timeout=60).returncode)
except subprocess.TimeoutExpired:
    sys.exit("timed out: " + sys.argv[3])' "$W/nopath" "$@"
}
if msg=$(bare "$BIN/cc65" cc65 $MODEL $INC -o "$W/bare.s" "$H/c/ret42.c" 2>&1 &&
        bare "$BIN/ca65" ca65 -I "$H/../../asminc" -o "$W/bare.o" "$W/bare.s" 2>&1 &&
        bare "$BIN/ld65" ld65 -C "$L/$CFGNAME.cfg" -o "$W/bare.bin" "$W/bare.o" "$L/$LIBNAME.lib" 2>&1); then
    pass=$((pass + 1))
else
    echo "ret42.c built by cc65, ca65 and ld65 started by a name not on PATH: $msg"
    fail=$((fail + 1))
fi
rm -rf "$W"
echo "native 65816 tests: $pass passed, $fail failed"
[ "$fail" -eq 0 ]

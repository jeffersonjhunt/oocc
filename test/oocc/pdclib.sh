#!/bin/sh
# oocc C1(e1): PDCLib's own tests, natively. Each PDCLib source the native library builds
# (libsrc/native816/Makefile) carries a test driver, a main() built with -DTEST; each is compiled with cc65
# --native816, linked with lib/native816.lib, and run in run816 (C1(e2): in a folder of its own holding the
# test_support/ its files go in, stdin from /dev/null), and must exit 0. The drivers listed below are
# not run, each for its reason, and the list must be exact: a listed driver that isn't built fails the run. An
# empty run fails, and strlen's driver must fail against a strlen() that counts one too many.
#
# Usage: test/oocc/pdclib.sh RUN816 BINDIR
# OOCC_OPT: options given to every native compile here, "-O" for the optimizer's run (C3(c), plans/c3-optimiser.md
# answer 2); empty, the compiler's own code.
set -e
# OOCC_MODEL: the data model (C4(c), spec/abi-65816.md section 9): small, the default, or large, which compiles
# with --data-model large and links lib/native816-large.lib by native816-large.cfg
case ${OOCC_MODEL:-small} in
    small) MODEL= ; LIBNAME=native816 ;;
    large) MODEL="--data-model large" ; LIBNAME=native816-large ;;
    *) echo "$0: OOCC_MODEL is small or large, not '$OOCC_MODEL'" >&2; exit 2 ;;
esac
[ $# -eq 2 ] || { echo "usage: $0 RUN816 BINDIR" >&2; exit 2; }
RUN816=$1
BIN=$2
H=$(cd "$(dirname "$0")" && pwd)
R=$H/../..
L=$R/lib
P=$R/libsrc/native816
[ -f "$L/$LIBNAME.lib" ] && [ -f "$L/$LIBNAME.cfg" ] ||
    { echo "no lib/$LIBNAME.lib: build it with make -C libsrc native816" >&2; exit 2; }
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-pdclib.XXXXXX")

# Not run, by driver name:
# - PDCLib's marker that the function is tested by another driver (TESTCASE( NO_TESTDRIVER ) always fails):
ELSEWHERE="abort_handler_s ignore_handler_s _PDCLIB_init_file_t strerrorlen_s _PDCLIB_load_lc_collate"
# - each one's main(), all of printf_testcases.h in one function, is larger than a bank unoptimised, so it
#   doesn't link; the string drivers (sprintf and its kin) run the same cases. With -O (C3(c)) they fit, and run
#   (only for the word -O itself: -Oi, -Or and -Os leave them out, as before):
STREAMS="fprintf printf vfprintf vprintf"
case " $OOCC_OPT " in *" -O "*) STREAMS= ;; esac
# - they need a 64-bit intmax_t:
INTMAX64="strtoimax strtoumax"
# - C4(c), the owner's answer "a" (plans/c4-large-data.md): in the large model with -O, the stream drivers' code is
#   still larger than its code bank (bank 1, native816-large.cfg), by the measured overflow: fprintf by 16,825
#   bytes, printf by 13,723, vfprintf by 17,377, vprintf by 16,985. Each is still built, and must still overflow:
#   one that links fails the run, so a stale entry shows.
LARGE_BIG=
if [ "$LIBNAME" = native816-large ]; then
    case " $OOCC_OPT " in *" -O "*) LARGE_BIG="fprintf printf vfprintf vprintf" ;; esac
fi
SKIP=" $(echo $ELSEWHERE $STREAMS $INTMAX64 $LARGE_BIG) "

# The functions the library has in assembly (libsrc/native816/string/, C3(a)): their drivers are built with
# -DREGTEST, which leaves out PDCLib's C copy of the function, so they test the library's.
ASM="memcpy memmove memset memcmp"

# run SRC [NAME]: 0 if SRC's driver built and exited 0; the reason otherwise
run() {
    n=${2:-$(basename "$1" .c)}
    reg=
    case " $ASM " in *" $n "*) reg=-DREGTEST ;; esac
    "$BIN/cc65" --native816 $MODEL $OOCC_OPT --standard c99 -DTEST $reg -I "$R/include/native816" -I "$R/include" \
        -I "$P/sys" -I "$P/pdclib/test_support" -o "$W/$n.s" "$1" >"$W/$n.log" 2>&1 &&
    "$BIN/ca65" -o "$W/$n.o" "$W/$n.s" >>"$W/$n.log" 2>&1 &&
    "$BIN/ld65" -C "$L/$LIBNAME.cfg" -o "$W/$n.bin" "$W/$n.o" "$L/$LIBNAME.lib" >>"$W/$n.log" 2>&1 ||
        { echo "$n: didn't build: $(grep -i -m1 'error' "$W/$n.log")"; return 1; }
    # In a folder of its own: the drivers write their files under test_support/, and stdin is /dev/null
    rm -rf "$W/run.$n"
    mkdir -p "$W/run.$n/test_support"
    set +e
    (cd "$W/run.$n" && "$RUN816" -x 400000000 "../$n.bin" </dev/null >"../$n.out" 2>&1)
    rc=$?
    set -e
    [ "$rc" -eq 0 ] || { echo "$n: exit $rc: $(head -3 "$W/$n.out")"; return 1; }
    # a few drivers (memcmp's, stdarg's) return 0 whatever their TESTCASEs found: a failed case's line counts too
    ! grep -q '^FAILED: ' "$W/$n.out" || { echo "$n: $(grep -m1 '^FAILED: ' "$W/$n.out")"; return 1; }
}

pass=0
fail=0
skipped=0
seen=" "
for src in $(make -s -C "$P" pdclib-srcs); do
    n=$(basename "$src" .c)
    seen="$seen$n "
    case " $LARGE_BIG " in
        *" $n "*)
            out=$(run "$P/$src") || true
            case "$out" in
                *"didn't build"*) grep -q "overflows memory area" "$W/$n.log" ||
                    { echo "FAIL: $n: listed as larger than a bank in the large model, but fails otherwise: $out";
                      fail=$((fail + 1)); } ;;
                *) echo "FAIL: $n: listed as larger than a bank in the large model, but it fits: take it off"
                   fail=$((fail + 1)) ;;
            esac ;;
    esac
    case "$SKIP" in
        *" $n "*) skipped=$((skipped + 1)); continue ;;
    esac
    if run "$P/$src"; then pass=$((pass + 1)); else fail=$((fail + 1)); fi
done
# and the drivers of those in assembly, whose C the library no longer builds
for n in $ASM; do
    if run "$P/pdclib/functions/string/$n.c"; then pass=$((pass + 1)); else fail=$((fail + 1)); fi
done
for n in $SKIP; do
    case "$seen" in
        *" $n "*) ;;
        *) echo "FAIL: $n is listed as not run, but the library doesn't build it"; fail=$((fail + 1)) ;;
    esac
done
if [ "$pass" -eq 0 ]; then
    echo "FAIL: no PDCLib driver ran"
    fail=$((fail + 1))
fi
# strlen's driver against a strlen that counts one too many must fail
sed 's/^    return rc;$/    return rc + 1;/' "$P/pdclib/functions/string/strlen.c" > "$W/strlen_bad.c"
if cmp -s "$P/pdclib/functions/string/strlen.c" "$W/strlen_bad.c"; then
    echo "FAIL: strlen.c no longer has the line the must-fail check breaks"
    fail=$((fail + 1))
elif run "$W/strlen_bad.c" strlen_bad >/dev/null; then
    echo "FAIL: strlen's driver passed against a broken strlen: the check can't fail"
    fail=$((fail + 1))
fi
rm -rf "$W"
echo "PDCLib's tests natively: $pass passed, $fail failed, $skipped not run (listed)"
[ "$fail" -eq 0 ]

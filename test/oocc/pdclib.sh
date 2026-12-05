#!/bin/sh
# oocc C1(e1): PDCLib's own tests, natively. Each PDCLib source the native library builds
# (libsrc/native816/Makefile) carries a test driver, a main() built with -DTEST; each is compiled with cc65
# --native816, linked with lib/native816.lib, and run in run816, and must exit 0. The drivers listed below are
# not run, each for its reason, and the list must be exact: a listed driver that isn't built fails the run. An
# empty run fails, and strlen's driver must fail against a strlen() that counts one too many.
#
# Usage: test/oocc/pdclib.sh RUN816 BINDIR
set -e
[ $# -eq 2 ] || { echo "usage: $0 RUN816 BINDIR" >&2; exit 2; }
RUN816=$1
BIN=$2
H=$(cd "$(dirname "$0")" && pwd)
R=$H/../..
L=$R/lib
P=$R/libsrc/native816
[ -f "$L/native816.lib" ] && [ -f "$L/native816.cfg" ] ||
    { echo "no lib/native816.lib: build it with make -C libsrc native816" >&2; exit 2; }
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-pdclib.XXXXXX")

# Not run, by driver name:
# - they need files, which come with C1(e2) (run816's host I/O):
FILES="clearerr fclose fgetpos fgets fopen fopen_s fputs fread freopen freopen_s fscanf fseek ftell
_PDCLIB_load_lc_collate _PDCLIB_load_lc_ctype _PDCLIB_load_lc_messages _PDCLIB_load_lc_monetary
_PDCLIB_load_lc_numeric _PDCLIB_load_lc_time _PDCLIB_load_lines perror puts remove rename scanf setbuf setvbuf
tmpfile_s ungetc vfscanf vscanf"
# - PDCLib's marker that the function is tested by another driver (TESTCASE( NO_TESTDRIVER ) always fails):
ELSEWHERE="abort_handler_s ignore_handler_s _PDCLIB_init_file_t strerrorlen_s"
# - their cases are written for a 32-bit or wider int (printf_testcases.h: 0x1234abcd passed as an int, %p
#   expected 32 bits wide, and the 16-bit expectations ignoring the precision), so they fail where int is 16
#   bits though printf gives C's answer; the vfprintf family's drivers also need files:
INT32="_PDCLIB_print fprintf printf snprintf sprintf vfprintf vprintf vsnprintf vsprintf"
# - they need a 64-bit intmax_t:
INTMAX64="strtoimax strtoumax"
SKIP=" $(echo $FILES $ELSEWHERE $INT32 $INTMAX64) "

# run SRC [NAME]: 0 if SRC's driver built and exited 0; the reason otherwise
run() {
    n=${2:-$(basename "$1" .c)}
    "$BIN/cc65" --native816 --standard c99 -DTEST -I "$R/include/native816" -I "$R/include" -I "$P/sys" \
        -I "$P/pdclib/test_support" -o "$W/$n.s" "$1" >"$W/$n.log" 2>&1 &&
    "$BIN/ca65" -o "$W/$n.o" "$W/$n.s" >>"$W/$n.log" 2>&1 &&
    "$BIN/ld65" -C "$L/native816.cfg" -o "$W/$n.bin" "$W/$n.o" "$L/native816.lib" >>"$W/$n.log" 2>&1 ||
        { echo "$n: didn't build: $(grep -i -m1 'error' "$W/$n.log")"; return 1; }
    set +e
    "$RUN816" -x 400000000 "$W/$n.bin" >"$W/$n.out" 2>&1
    rc=$?
    set -e
    [ "$rc" -eq 0 ] || { echo "$n: exit $rc: $(head -3 "$W/$n.out")"; return 1; }
}

pass=0
fail=0
skipped=0
seen=" "
for src in $(make -s -C "$P" pdclib-srcs); do
    n=$(basename "$src" .c)
    seen="$seen$n "
    case "$SKIP" in
        *" $n "*) skipped=$((skipped + 1)); continue ;;
    esac
    if run "$P/$src"; then pass=$((pass + 1)); else fail=$((fail + 1)); fi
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

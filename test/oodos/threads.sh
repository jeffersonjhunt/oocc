#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc#254: C11's threads and the thread-safe library on OODOS 2.17, the threads design's tests 13 to 15 (the oocs
# wiki's "OODOS threads and OOGS jobs", section 10): call_results_and_errno_are_each_threads,
# malloc_waits_for_the_heap and c11_threads_calls; and from the review of pull request 258,
# timed_waits_far_deadline_succeed and stream_reads_are_locked. Each is said by the harness (threads.cpp) with what
# it guards.
#
# THTEST.816 (thtest.c, with thold.s: an object as oocc 1.13.0 built it) on an OOFS volume with a folder DIR, run by
# the harness on the card test/oodos/threads-card.pin names (an OODOS 2.17 beta with threads, from oodos 404f8dc1:
# threads-card-src.pin), its kit, and its kernel's labels (ci/fetch-card.sh --labels), on two CPUs (CPU 1 on, oocc
# issue 255). No test uses time: they wait on holds, lines and the program's thread records asleep.
#
# oocc#293, -muldiv: MDTEST.816 (mdtest.c, built with -muldiv) on the same volume and card, for muldiv_two_cpus on
# kit oo2/0.17's machine (revision 7's north bridge, with the multiply and divide unit; two CPUs) and
# muldiv_needs_rev7 on kit oo2/0.16's (revision 6's, without it), each said by the harness with what it guards.
#
# Usage: test/oodos/threads.sh BINDIR [OUTDIR]     OUTDIR keeps the harness's output
set -e
export SOURCE_DATE_EPOCH="${SOURCE_DATE_EPOCH:-1796385600}"
[ $# -ge 1 ] || { echo "usage: $0 BINDIR [OUTDIR]" >&2; exit 2; }
BIN=$(cd "$1" && pwd)
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../.." && pwd)
[ -f "$R/lib/oodos.lib" ] && [ -f "$R/lib/oodos.cfg" ] ||
    { echo "no lib/oodos.lib: build it with make lib" >&2; exit 2; }
OOFS=$(sh "$R/ci/fetch-pin.sh" oofs)
CARD=$(sh "$R/ci/fetch-card.sh" --pin threads-card.pin)
KIT=$(sh "$R/ci/fetch-card.sh" --pin threads-card.pin --kit)
LBL=$(sh "$R/ci/fetch-card.sh" --pin threads-card.pin --labels)
PIN=$(head -1 "$R/util/run816/ooe-6502.pin")
OOE=${OOCC_CACHE:-$HOME/.cache/oocc}/ooe-6502-$PIN
B816=$(mktemp -d "${TMPDIR:-/tmp}/oocc-threads-run816.XXXXXX")
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-threads.XXXXXX")
trap 'rm -rf "$W" "$B816"' EXIT
[ -f "$OOE/.oocc-built" ] || sh "$R/ci/run816.sh" "$B816" >/dev/null
OUT=${2:-$W/out}
mkdir -p "$OUT"
HOSTCC=${HOSTCC:-gcc}

cmake -S "$H" -B "$W/harness" -DCMAKE_BUILD_TYPE=Release -Dooe-6502_DIR="$OOE/build" >"$W/harness.log" 2>&1 &&
    cmake --build "$W/harness" --target oodosthreads >>"$W/harness.log" 2>&1 ||
    { cat "$W/harness.log"; echo "FAIL: the harness"; exit 1; }
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -o "$W/mkfs.oofs" \
    "$OOFS/cmd/mkfs.c" "$OOFS"/lib/*.c "$OOFS"/host/*.c
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -I "$OOFS/cmd" -I "$OOFS/fuse" \
    -o "$W/oofs" "$OOFS/cmd/oofs.c" "$OOFS/cmd/vol.c" "$OOFS/cmd/osg.c" "$OOFS/cmd/bundle.c" "$OOFS/fuse/fmap.c" \
    "$OOFS"/lib/*.c "$OOFS"/host/*.c

"$BIN/cl65" -t oodos -O -o "$W/THTEST.816" "$H/thtest.c" "$H/thold.s"
"$BIN/cl65" -t oodos -O -muldiv -o "$W/MDTEST.816" "$H/mdtest.c"
V=$W/TESTS.IMG
"$W/mkfs.oofs" -q -s 1024K -b 1024 -n 2048 -L Tests -T 2026-12-04T12:00:00 "$V"
"$W/oofs" "$V" mkdir :/DIR
"$W/oofs" "$V" cp "$W/THTEST.816" :/THTEST.816
"$W/oofs" "$V" cp "$W/MDTEST.816" :/MDTEST.816

"$W/harness/oodosthreads" "$OOE/$KIT" "$CARD" "$V" "$LBL" "$OOE/oo2/0.17" "$OOE/oo2/0.16" >"$OUT/threads.txt" 2>&1 &&
    rc=0 || rc=$?
cat "$OUT/threads.txt"
[ $rc -eq 0 ] || { echo "threads: FAIL (the harness's exit $rc)"; exit 1; }
echo "threads: passed"

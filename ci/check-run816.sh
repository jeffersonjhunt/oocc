#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# run816's self-test (oocc C0, U4): the hand-written 65816 program in util/run816/test must print its line and
# exit 42, also when -x allows exactly the cycles it needs; the same program built with -D WRONG (exit 43) must be
# rejected, so this check is seen to fail. Its -D TRAP build (a BRK) must exit 255 as a trap, and its -D SPIN
# build must exit 254 under -x: the two ways a compiled test that crashes or hangs will fail. And --irq's IRQs
# (util/run816/test/irq.s) are counted, and --profile changes nothing a run shows and writes the same profile twice.
#
# Usage: ci/check-run816.sh RUN816 BINDIR    (BINDIR holds this tree's ca65 and ld65)

set -e
[ $# -eq 2 ] || { echo "usage: $0 RUN816 BINDIR" >&2; exit 2; }
RUN816=$1
BIN=$2
T=$(cd "$(dirname "$0")/../util/run816/test" && pwd)
W=$(mktemp -d "${TMPDIR:-/tmp}/check-run816.XXXXXX")
EXPECT="run816 self-test: native, JSL to bank 2, stack-relative"

build() { # build NAME [ca65 options]
    n=$1; shift
    "$BIN/ca65" --cpu 65816 "$@" -o "$W/$n.o" "$T/selftest.s"
    "$BIN/ld65" -C "$T/selftest.cfg" -o "$W/$n.bin" "$W/$n.o"
}

# check NAME [run816 options]: 0 if the image printed EXPECT and exited 42.
check() {
    n=$1; shift
    set +e
    out=$("$RUN816" -c "$@" "$W/$n.bin" 2>"$W/$n.err")
    rc=$?
    set -e
    echo "$n $*: exit $rc, printed \"$out\", $(cat "$W/$n.err")"
    [ "$rc" -eq 42 ] && [ "$out" = "$EXPECT" ]
}

"$RUN816" --version
build good
build wrong -D WRONG
build trap -D TRAP
build spin -D SPIN
fail() { echo "FAIL: $*"; rm -rf "$W"; exit 1; }
check good || fail "run816's self-test"
# The cycles it took, from -c's "N cycles": with exactly that limit it must still finish (not time out).
cycles=$(sed -n 's/^\([0-9][0-9]*\) cycles$/\1/p' "$W/good.err")
[ -n "$cycles" ] || fail "run816 -c printed no cycle count"
check good -x "$cycles" || fail "the self-test timed out with -x $cycles, the cycles it needs"
set +e
"$RUN816" "$W/trap.bin" >/dev/null 2>"$W/trap.err"; rc=$?
set -e
echo "trap: exit $rc, $(cat "$W/trap.err")"
[ $rc -eq 255 ] && grep -q trapped "$W/trap.err" || fail "a BRK didn't exit 255 as a trap"
set +e
"$RUN816" -x 100000 "$W/spin.bin" >/dev/null 2>"$W/spin.err"; rc=$?
set -e
echo "spin -x 100000: exit $rc, $(cat "$W/spin.err")"
[ $rc -eq 254 ] || fail "a program that never returns didn't exit 254 under -x"
if check wrong; then
    fail "the -D WRONG build (exit 43) passed: the check can't fail"
fi
# The host I/O self-test (util/run816/test/hostio.s, spec/run816-hostio.md): one mailbox request of each kind.
# With "xy" on stdin and one argument it prints "mailbox: ok" and exits 42; without the argument its last check
# must fail (exit 9). It runs in the work folder, where the file it looks for isn't.
"$BIN/ca65" --cpu 65816 -o "$W/hostio.o" "$T/hostio.s"
"$BIN/ld65" -C "$T/hostio.cfg" -o "$W/hostio.bin" "$W/hostio.o"
set +e
out=$(cd "$W" && printf xy | "$RUN816" hostio.bin arg1 2>"$W/hostio.err"); rc=$?
set -e
echo "hostio arg1: exit $rc, printed \"$out\", $(cat "$W/hostio.err")"
[ "$rc" -eq 42 ] && [ "$out" = "mailbox: ok" ] || fail "run816's host I/O self-test"
set +e
(cd "$W" && printf xy | "$RUN816" hostio.bin >/dev/null 2>&1); rc=$?
set -e
[ "$rc" -eq 9 ] || fail "the host I/O self-test without its argument exited $rc, not 9: its checks can't fail"
# Arguments that don't fit the program's room (hostio.s offers 64 bytes) stop run816: exit 255, with a message
long=$(printf '%080d' 0)
set +e
(cd "$W" && printf xy | "$RUN816" hostio.bin "$long" >/dev/null 2>"$W/long.err"); rc=$?
set -e
[ "$rc" -eq 255 ] && grep -q "arguments need" "$W/long.err" ||
    fail "arguments too long for the program: exit $rc, not 255 with a message"
# --irq (util/run816/test/irq.s): no IRQ without it; one with --irq, taken once though held until taken; three
# with --irq-every; none while I is set
"$BIN/ca65" --cpu 65816 -o "$W/irq.o" "$T/irq.s"
"$BIN/ld65" -C "$T/hostio.cfg" -o "$W/irq.bin" "$W/irq.o"
"$BIN/ca65" --cpu 65816 -D MASKED -o "$W/masked.o" "$T/irq.s"
"$BIN/ld65" -C "$T/hostio.cfg" -o "$W/masked.bin" "$W/masked.o"
irq() { # irq EXPECT IMAGE [run816 options]
    e=$1; i=$2; shift 2
    set +e
    "$RUN816" -x 2000000 "$@" "$W/$i.bin" >/dev/null 2>"$W/irq.err"; rc=$?
    set -e
    echo "$i $*: exit $rc $(cat "$W/irq.err")"
    [ "$rc" -eq "$e" ] || fail "run816 $* with $i.s's image exited $rc, not $e"
}
irq 0 irq
irq 1 irq --irq 100 --irq-handler 010002
irq 3 irq --irq 100 --irq-every 1000 --irq-handler 010002
irq 0 masked --irq 100 --irq-every 1000 --irq-handler 010002
"$RUN816" --irq 100 "$W/irq.bin" >/dev/null 2>&1 && fail "--irq without --irq-handler was taken" || true
# --profile (oocc issue 51, doc/guide/profile.md), on the host I/O self-test: the run prints, exits and counts as
# without it; a second run writes the same profile, byte for byte; and ooprof's report of it adds up exactly, with
# the host waits given apart
prof() { # prof NAME [run816 options]: hostio.bin's run, its stdout in NAME.out, stderr NAME.err, exit NAME.rc
    n=$1; shift
    set +e
    (cd "$W" && printf xy | "$RUN816" -c "$@" hostio.bin arg1 >"$n.out" 2>"$n.err"); echo $? >"$W/$n.rc"
    set -e
}
prof plain
prof p1 --profile p1.prof
prof p2 --profile p2.prof
for f in out err rc; do
    cmp -s "$W/plain.$f" "$W/p1.$f" || fail "--profile changed run816's $f: $(cat "$W/plain.$f") / $(cat "$W/p1.$f")"
done
cmp -s "$W/p1.prof" "$W/p2.prof" || fail "two runs of the same program and input wrote different profiles"
python3 -I "$(dirname "$0")/../util/profile/ooprof.py" report "$W/p1" --json --all >"$W/p1.json" ||
    fail "ooprof report refused run816's profile"
python3 -I -c '
import json, sys
r = json.load(open(sys.argv[1]))
assert r["instructions"] + r["entry"] + r["dma"] == r["total"], "the rows do not add up to the total"
assert sum(f["cycles"] for f in r["functions"]) == r["instructions"], "the functions do not add up"
assert r["hostwait"] and r["hostwait"]["requests"] > 0 and 0 < r["hostwait"]["cycles"] < r["instructions"], \
    "no host waits counted"
w = r["hostwait"]
print("profile: %d cycles, %d of them in %d host waits" % (r["total"], w["cycles"], w["requests"]))
' "$W/p1.json" || fail "ooprof's report of run816's profile"
echo "run816 self-test passed; the -D WRONG build was rejected; trap 255, timeout 254; host I/O, and its check fails;" \
    "--irq; --profile"
rm -rf "$W"

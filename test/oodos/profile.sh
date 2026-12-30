#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oodosrun -p (oocc issue 52, doc/guide/profile.md): a program profiled under OODOS 2.x, on the card card.pin names,
# with the card's labels (ci/fetch-card.sh --labels). PROF.816 (prof.c, built with the debug file, the labels and
# the map) runs twice, each time on a volume of its own: once after the runner as run.sh builds it, and once after
# a runner with 8 KB more data, so that OODOS loads the program somewhere else. Then:
#
#   - each run's split (the program, OODOS on its behalf, interrupts, other processes, idle) adds up exactly to the
#     harness's own count of the run's cycles, from the program's start to its exit line, and to the profile's total
#     (ooprof's report refuses a profile whose split doesn't);
#   - the program was loaded at different addresses the two times, and ooprof's report gives the same by function
#     for the program's own code: each function's own cycles, calls and bytes, and each C line's cycles. (A
#     function's inclusive cycles hold OODOS's work for it, which can depend on where the program is: its end frees
#     its memory, found in the page allocator's table.)
#   - memcpy's block-move stub, which LARGE builds and runs on the program's stack, is the program's, under its own
#     name in ooprof's report (oocc issue 93), not OODOS's;
#   - ooprof's diff of the two runs finds their output the same.
#
# And oodosrun -m (oocc issue 61): PAGES.816 (pages.c) takes blocks from OODOS and gives them back, counting the most
# it held from MEM_INFO, and is run with -m and -p both (the profiler on the heap meter): the harness's heap line,
# read from outside, must be the program's own count.
#
# And oodosrun -k (oocc issue 88): KEYS.816 (keys.c) reads a line from the console, and a key script types it on the
# USB card's keyboard (text, a key with Shift held, Enter): the program must say the line back, and the harness that
# it played the whole script.
#
# Usage: test/oodos/profile.sh BINDIR
set -e
# No host time in what is made here (oocc#106): ca65, cc65, ar65 and (from oofs#8) oofs record SOURCE_DATE_EPOCH's
# time, 2026-12-04 12:00:00 UTC (the harness's clock), unless it is set already
export SOURCE_DATE_EPOCH="${SOURCE_DATE_EPOCH:-1796385600}"
[ $# -ge 1 ] || { echo "usage: $0 BINDIR" >&2; exit 2; }
BIN=$(cd "$1" && pwd)
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../.." && pwd)
[ -f "$R/lib/oodos.lib" ] && [ -f "$R/lib/oodos.cfg" ] ||
    { echo "no lib/oodos.lib: build it with make lib" >&2; exit 2; }
OOFS=$(sh "$R/ci/fetch-pin.sh" oofs)
CARD=$(sh "$R/ci/fetch-card.sh")
KIT=$(sh "$R/ci/fetch-card.sh" --kit)
LBL=$(sh "$R/ci/fetch-card.sh" --labels)
PIN=$(head -1 "$R/util/run816/ooe-6502.pin")
OOE=${OOCC_CACHE:-$HOME/.cache/oocc}/ooe-6502-$PIN
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-oodos-profile.XXXXXX")
trap 'rm -rf "$W"' EXIT
[ -f "$OOE/.oocc-built" ] || sh "$R/ci/run816.sh" "$W/run816" >/dev/null
HOSTCC=${HOSTCC:-gcc}

cmake -S "$H" -B "$W/harness" -DCMAKE_BUILD_TYPE=Release -Dooe-6502_DIR="$OOE/build" >"$W/harness.log" 2>&1 &&
    cmake --build "$W/harness" >>"$W/harness.log" 2>&1 || { cat "$W/harness.log"; echo "FAIL: the harness"; exit 1; }
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -o "$W/mkfs.oofs" \
    "$OOFS/cmd/mkfs.c" "$OOFS"/lib/*.c "$OOFS"/host/*.c
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -I "$OOFS/cmd" -I "$OOFS/fuse" \
    -o "$W/oofs" "$OOFS/cmd/oofs.c" "$OOFS/cmd/vol.c" "$OOFS/cmd/osg.c" "$OOFS/cmd/bundle.c" "$OOFS/fuse/fmap.c" \
    "$OOFS"/lib/*.c "$OOFS"/host/*.c

# The program, with its debug file, labels and map; the two runners
mkdir -p "$W/a" "$W/b"
"$BIN/cl65" -t oodos -O -g -Wl --dbgfile,"$W/prof.dbg" -Ln "$W/prof.lbl" -m "$W/prof.map" -o "$W/PROF.816" \
    "$H/prof.c"
"$BIN/cl65" -t oodos -O -o "$W/a/RUNNER.816" "$H/runner.c"
printf '\t.segment "RODATA"\n\t.res 8192\n' >"$W/pad.s"
"$BIN/cl65" -t oodos -O -o "$W/b/RUNNER.816" "$H/runner.c" "$W/pad.s"
STACK=$(od -An -tu2 -j16 -N2 "$W/PROF.816" | tr -d ' ')
for v in a b; do
    cp "$W/PROF.816" "$W/$v/PROF.816"
    printf 'PROF.816\n' >"$W/$v/LIST.TXT"
    "$W/mkfs.oofs" -q -s 1024K -b 1024 -n 4096 -L Tests -T 2026-12-04T12:00:00 "$W/$v.img"
    for f in RUNNER.816 PROF.816 LIST.TXT; do "$W/oofs" "$W/$v.img" cp "$W/$v/$f" ":/$f"; done
    for f in dbg lbl map; do cp "$W/prof.$f" "$W/$v/prof.$f"; done
    if ! "$W/harness/oodosrun" -d "$W/$v" -p "$W/$v/prof.prof" -l "$LBL" "$OOE/$KIT" "$CARD" "$W/$v.img" "$STACK" \
        >"$W/$v/com1.txt" 2>"$W/$v/harness.txt"; then
        cat "$W/$v/com1.txt" "$W/$v/harness.txt"
        echo "FAIL: oodosrun -p, run $v"
        exit 1
    fi
    sed -n '/^run: /,/^exit: /p' "$W/$v/com1.txt" | sed '1d;$d' >"$W/$v/prof.out"
    python3 -I "$R/util/profile/ooprof.py" report "$W/$v/prof" --all --json >"$W/$v/report.json" ||
        { echo "FAIL: ooprof report, run $v"; exit 1; }
done
grep -qx 'fib 610, hash 36ee1ae7, 7' "$W/a/prof.out" || { cat "$W/a/com1.txt"; echo "FAIL: PROF.816's output"; exit 1; }

python3 -I - "$W/a" "$W/b" <<'EOF'
import json, re, sys

def run(d):
    r = json.load(open(d + "/report.json"))
    said = open(d + "/harness.txt").read()
    m = re.search(r"^profile: (\d+) cycles: PROF\.816$", said, re.M)
    assert m, "%s: the harness said no profile line" % d
    segs = [l.split()[2] for l in open(d + "/prof.prof") if l.startswith("segment ")]
    return r, int(m.group(1)), segs

ok = True
(ra, na, sa), (rb, nb, sb) = run(sys.argv[1]), run(sys.argv[2])
for name, r, n in (("a", ra, na), ("b", rb, nb)):
    s = r["oodos"]
    split = sum(s[k] for k in ("program", "oodos", "interrupts", "other", "idle"))
    print("run %s: %d cycles from the program's start to its exit line; the split: the program %d, OODOS %d, "
          "interrupts %d, other processes %d, idle %d" % (name, n, s["program"], s["oodos"], s["interrupts"],
                                                         s["other"], s["idle"]))
    if not (split == r["total"] == n):
        print("FAIL: run %s's split (%d) and total (%d) aren't the harness's %d cycles" % (name, split, r["total"], n))
        ok = False
print("loaded at: %s and %s" % (" ".join(sa), " ".join(sb)))
if sa == sb:
    print("FAIL: the program was loaded at the same addresses both times: the second runner moved nothing")
    ok = False

def own(r):  # the program's functions (its debug file's or its map's), and its C lines
    return ({f["name"]: (f["cycles"], f["calls"], f["bytes"]) for f in r["functions"] if f["module"] or f["file"]},
            {(x["file"], x["line"]): x["cycles"] for x in r["lines"]})

(fa, la), (fb, lb) = own(ra), own(rb)
if "fib" not in fa or fa["fib"][1] != 1973:
    print("FAIL: fib isn't named, or not called 1,973 times: %r" % (fa.get("fib"),))
    ok = False
for k in sorted(set(fa) | set(fb)):
    if fa.get(k) != fb.get(k):
        print("FAIL: %s: %r loaded one way, %r the other" % (k, fa.get(k), fb.get(k)))
        ok = False
if la != lb:
    print("FAIL: the C lines' cycles differ between the two loads")
    ok = False
print("the program's %d functions and %d C lines: the same at both addresses" % (len(fa), len(la)))
for name, d, r in (("a", sys.argv[1], ra), ("b", sys.argv[2], rb)):  # memcpy's stub (oocc issue 93)
    # The program's split is its own instructions' cycles (less the N lines', not its own), in its segments and on
    # its stack, and the DMA taken from them: so the stub's are in it, not OODOS's.
    code, ins, notown = [], {}, {}
    for l in open(d + "/prof.prof"):
        f = l.split()
        if f and f[0] in ("segment", "stack"):
            a, n = int(f[-4 if f[0] == "segment" else 1], 16), int(f[-3 if f[0] == "segment" else 2])
            code.append((a, a + n))
        elif f and f[0] == "I":
            ins[int(f[1], 16)] = int(f[4])
        elif f and f[0] == "N":
            notown[int(f[1], 16)] = int(f[2])
    own = sum(c - notown.get(a, 0) for a, c in ins.items() if any(lo <= a < hi for lo, hi in code))
    stubs = [f for f in r["functions"] if f["name"] == "(block-move stubs on the stack)"]
    if not stubs or stubs[0]["cycles"] == 0:
        print("FAIL: run %s: no cycles in memcpy's stub on the stack, by that name" % name)
        ok = False
    elif not r["oodos"]["program"] - r["dma"] <= own <= r["oodos"]["program"]:
        print("FAIL: run %s: the program's split (%d) isn't its code's and its stack's cycles (%d): the stub's "
              "(%d) aren't the program's" % (name, r["oodos"]["program"], own, stubs[0]["cycles"]))
        ok = False
sys.exit(0 if ok else 1)
EOF
python3 -I "$R/util/profile/ooprof.py" diff "$W/a/prof" "$W/b/prof" >"$W/diff.txt" ||
    { cat "$W/diff.txt"; echo "FAIL: ooprof diff of the two runs"; exit 1; }
# -m: PAGES.816's heap, from outside and from inside
mkdir -p "$W/c"
"$BIN/cl65" -t oodos -O -o "$W/c/PAGES.816" "$H/pages.c"
printf 'PAGES.816\n' >"$W/c/LIST.TXT"
"$W/mkfs.oofs" -q -s 1024K -b 1024 -n 4096 -L Tests -T 2026-12-04T12:00:00 "$W/c.img"
for f in PAGES.816 LIST.TXT; do "$W/oofs" "$W/c.img" cp "$W/c/$f" ":/$f"; done
"$W/oofs" "$W/c.img" cp "$W/a/RUNNER.816" :/RUNNER.816
if ! "$W/harness/oodosrun" -d "$W/c" -p "$W/c/pages.prof" -m -l "$LBL" "$OOE/$KIT" "$CARD" "$W/c.img" \
    "$(od -An -tu2 -j16 -N2 "$W/c/PAGES.816" | tr -d ' ')" >"$W/c/com1.txt" 2>"$W/c/harness.txt"; then
    cat "$W/c/com1.txt" "$W/c/harness.txt"
    echo "FAIL: oodosrun -m -p"
    exit 1
fi
said=$(sed -n 's/^pages \([0-9]*\) blocks \([0-9]*\)$/\1 \2/p' "$W/c/com1.txt")
seen=$(sed -n 's/^heap: \([0-9]*\) pages (\([0-9]*\) bytes) at most, in \([0-9]*\) blocks at most: PAGES\.816$/\1 \3 \2/p' \
    "$W/c/harness.txt")
set -- $said
case "$said" in *[0-9]*) ;; *) cat "$W/c/com1.txt"; echo "FAIL: PAGES.816 said no count"; exit 1 ;; esac
if [ "$seen" != "$1 $2 $(($1 * 256))" ] || [ "$1" -lt 8 ] || [ "$2" -lt 2 ]; then
    cat "$W/c/com1.txt" "$W/c/harness.txt"
    echo "FAIL: oodosrun -m's heap ($seen) isn't PAGES.816's own count by MEM_INFO ($said)"
    exit 1
fi
# -k: KEYS.816's line, typed on the USB keyboard by a key script. KEYS.816 runs on the main screen's terminal, which
# the keyboard's keys go to, started there by -t once the runner (with no runs) has ended: from OODOS 2.13 a program on
# COM1's terminal gets none of them (oocc#241). What it says is on the screen, which oodosrun writes to stderr.
mkdir -p "$W/k"
"$BIN/cl65" -t oodos -O -o "$W/k/KEYS.816" "$H/keys.c"
printf '# KEYS.816 runs on the main screen (-t)\n' >"$W/k/LIST.TXT"
printf '# Hello, keys! and Enter\nwait 200\ntype Hello, keys\nkey E1+1E\nwait 100\nkey 28\n' >"$W/k/keys.txt"
"$W/mkfs.oofs" -q -s 1024K -b 1024 -n 4096 -L Tests -T 2026-12-04T12:00:00 "$W/k.img"
for f in KEYS.816 LIST.TXT; do "$W/oofs" "$W/k.img" cp "$W/k/$f" ":/$f"; done
"$W/oofs" "$W/k.img" cp "$W/a/RUNNER.816" :/RUNNER.816
if ! "$W/harness/oodosrun" -d "$W/k" -k "$W/k/keys.txt" -t T:/KEYS.816 "$OOE/$KIT" "$CARD" "$W/k.img" \
    "$(od -An -tu2 -j16 -N2 "$W/k/KEYS.816" | tr -d ' ')" >"$W/k/com1.txt" 2>"$W/k/harness.txt"; then
    cat "$W/k/com1.txt" "$W/k/harness.txt"
    echo "FAIL: oodosrun -k"
    exit 1
fi
if ! grep -qx 'keys: Hello, keys!' "$W/k/harness.txt" ||
    ! grep -qx 'keys: 3 of 3 lines played: T:/KEYS.816' "$W/k/harness.txt"; then
    cat "$W/k/com1.txt" "$W/k/harness.txt"
    echo "FAIL: oodosrun -k: KEYS.816 didn't say the line the script typed, or the script wasn't all played"
    exit 1
fi
echo "oodosrun -k: KEYS.816 read the line a key script typed on the USB keyboard"
echo "oodosrun -m: PAGES.816 held at most $1 pages in $2 blocks, by MEM_INFO from inside and by the table from outside"
echo "oodosrun -p: the split adds up to the run's cycles; the same report by function at two load addresses"

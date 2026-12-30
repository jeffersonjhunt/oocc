#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc issue 158 (step 3 of oodos issue 40's design): argv[0], getenv, setenv and unsetenv under OODOS 2.14, and
# CA65.816 and LD65.816 finding their folders from argv[0]. On the emulated OO-2, on the card env-card.pin names
# (ci/fetch-card.sh --pin env-card.pin): OODOS 2.14, whose PROC_PATH and environment card.pin's OODOS hadn't
# before 2.17 (oocc#241); run.sh's LEAN/ARGS.816 checks argv[0] there against the host runner's, the same T:/ path.
#
# A volume made as run.sh makes its own, its runs by RUNNER.816 (runner.c), from LIST.TXT:
#
#   - ENV.816 (env.c) "path" run by a bare name, by a relative path, by a path with "..", by a full path, from the
#     root and from a folder, and a copy of it in SUB/: its argv[0] must be its file's full path each time, never the
#     name as typed or the folder it was run from.
#   - ENV.816 "parent": getenv, setenv and unsetenv, a pointer getenv gave kept through later calls, and a child and
#     a grandchild run by spawnv that see the variables set (a copy: what the child sets isn't seen by its parent).
#     env.c says what it checks.
#   - ENV.816 "spawnvp" (oocc#163, step 2 of oodos#214): spawnvp looks for a bare name in PATH's entries alone, as
#     OODOS's shell does. PROG.816, a copy of ENV.816, is in P1/, P2/ and REL/BIN/; env.c sets PATH for each case and
#     the copy found says its argv[0]: an entry found after a missing one; the earlier of two entries; the name as
#     typed; relative entries (BIN, .., ../P2, ., /P2) read from the current folder at each search; empty, blank,
#     missing, file and unmounted-volume entries passed over; an entry whose path is OODOS's longest (511
#     characters) looked in, and one a character longer passed over whole, never cut short: cut short, its .816 try
#     would name P1/PROG.81, a program (type X816) put there to catch it; PATH unset, empty or with no entry, a bare
#     name ENOENT while a path still runs; and a name not found ENOENT.
#   - The tools in the host's layout, OOCC/BIN/CA65.816 and LD65.816 beside OOCC/ASMINC, OOCC/CFG and OOCC/LIB, run
#     from another folder with no -I, -L or config path: ORDER.S's '.include "order.inc"' must find OOCC/ASMINC's;
#     HELLO.S (a C program, compiled here by cc65) must assemble, its '.macpack longbranch' found in OOCC/ASMINC
#     (as LONGBRANCH.MAC: OODOS compares names without case), and link with oodos.cfg and oodos.lib from OOCC/CFG
#     and OOCC/LIB, and run. The same tools in a flat folder, FLAT/, must find FLAT/ASMINC's (the folder itself when it
#     isn't named BIN). With OOCC_HOME set (ENV.816 "with") to ALT, ALT/ASMINC's must be found first: the variables
#     come before the tool's own folder. Each ORDER.INC says which it is (.out). A message names the tool as the
#     host's does, "ca65:", not CA65.816's file name.
#
# Usage: test/oodos/env.sh BINDIR [OUTDIR]     OUTDIR keeps COM1's text and the harness's stderr
set -e
# No host time in what is made here (oocc#106): SOURCE_DATE_EPOCH's time, 2026-12-04 12:00:00 UTC (the harness's
# clock), unless it is set already
export SOURCE_DATE_EPOCH="${SOURCE_DATE_EPOCH:-1796385600}"
[ $# -ge 1 ] || { echo "usage: $0 BINDIR [OUTDIR]" >&2; exit 2; }
BIN=$(cd "$1" && pwd)
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../.." && pwd)
[ -f "$R/lib/oodos.lib" ] && [ -f "$R/lib/oodos.cfg" ] ||
    { echo "no lib/oodos.lib: build it with make lib" >&2; exit 2; }
OOFS=$(sh "$R/ci/fetch-pin.sh" oofs)
CARD=$(sh "$R/ci/fetch-card.sh" --pin env-card.pin)
KIT=$(sh "$R/ci/fetch-card.sh" --pin env-card.pin --kit)
PIN=$(head -1 "$R/util/run816/ooe-6502.pin")
OOE=${OOCC_CACHE:-$HOME/.cache/oocc}/ooe-6502-$PIN
B816=$(mktemp -d "${TMPDIR:-/tmp}/oocc-env-run816.XXXXXX")
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-env.XXXXXX")
trap 'rm -rf "$W" "$B816"' EXIT
[ -f "$OOE/.oocc-built" ] || sh "$R/ci/run816.sh" "$B816" >/dev/null
OUT=${2:-$W/out}
mkdir -p "$OUT"
HOSTCC=${HOSTCC:-gcc}

# The harness, and oofs's tools (as run.sh builds them)
cmake -S "$H" -B "$W/harness" -DCMAKE_BUILD_TYPE=Release -Dooe-6502_DIR="$OOE/build" >"$W/harness.log" 2>&1 &&
    cmake --build "$W/harness" >>"$W/harness.log" 2>&1 || { cat "$W/harness.log"; echo "FAIL: the harness"; exit 1; }
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -o "$W/mkfs.oofs" \
    "$OOFS/cmd/mkfs.c" "$OOFS"/lib/*.c "$OOFS"/host/*.c
"$HOSTCC" -std=c99 -O1 -I "$OOFS/include" -I "$OOFS/lib" -I "$OOFS/host" -I "$OOFS/cmd" -I "$OOFS/fuse" \
    -o "$W/oofs" "$OOFS/cmd/oofs.c" "$OOFS/cmd/vol.c" "$OOFS/cmd/osg.c" "$OOFS/cmd/bundle.c" "$OOFS/fuse/fmap.c" \
    "$OOFS"/lib/*.c "$OOFS"/host/*.c

# The programs, and the tools (src/oodos-tools.sh, as asm.sh builds them)
"$BIN/cl65" -t oodos -O -o "$W/RUNNER.816" "$H/runner.c"
"$BIN/cl65" -t oodos -O -o "$W/ENV.816" "$H/env.c"
sh "$R/src/oodos-tools.sh" "$W/tools" >"$W/tools.log" 2>&1 ||
    { cat "$W/tools.log"; echo "FAIL: src/oodos-tools.sh"; exit 1; }
printf '#include <stdio.h>\nint main (void) { puts ("hello from HELLO.816"); return 0; }\n' >"$W/hello.c"
"$BIN/cc65" -t oodos -O -o "$W/HELLO.S" "$W/hello.c"
printf '.include "order.inc"\n' >"$W/ORDER.S"

V=$W/TESTS.IMG
"$W/mkfs.oofs" -q -s 4096K -b 1024 -n 2048 -L Tests -T 2026-12-04T12:00:00 "$V"
for d in SUB P1 P2 REL REL/BIN WORK OOCC OOCC/BIN OOCC/ASMINC OOCC/CFG OOCC/LIB FLAT FLAT/ASMINC ALT ALT/ASMINC; do
    "$W/oofs" "$V" mkdir ":/$d"
done
for f in RUNNER.816 ENV.816; do "$W/oofs" "$V" cp "$W/$f" ":/$f"; done
"$W/oofs" "$V" cp "$W/ENV.816" :/SUB/ENV.816
for d in P1 P2 REL/BIN; do "$W/oofs" "$V" cp "$W/ENV.816" ":/$d/PROG.816"; done
"$W/oofs" "$V" cp "$W/ENV.816" :/P1/PROG.81
"$W/oofs" "$V" settype :/P1/PROG.81 X816
for t in CA65 LD65; do "$W/oofs" "$V" cp "$W/tools/$t.816" ":/OOCC/BIN/$t.816"; done
"$W/oofs" "$V" cp "$W/tools/CA65.816" :/FLAT/CA65.816
"$W/oofs" "$V" cp "$R/lib/oodos.cfg" :/OOCC/CFG/oodos.cfg
"$W/oofs" "$V" cp "$R/lib/oodos.lib" :/OOCC/LIB/oodos.lib
# the macro packages ca65's .macpack reads from its include path (cc65's output asks for longbranch)
for f in "$R"/asminc/*.mac; do "$W/oofs" "$V" cp "$f" ":/OOCC/ASMINC/$(basename "$f" | tr a-z A-Z)"; done
for d in OOCC FLAT ALT; do
    printf '.out "order: %s"\n' "$d" >"$W/order-$d.inc"
    "$W/oofs" "$V" cp "$W/order-$d.inc" ":/$d/ASMINC/ORDER.INC"
done
for f in HELLO.S ORDER.S; do "$W/oofs" "$V" cp "$W/$f" ":/WORK/$f"; done

cat >"$W/LIST.TXT" <<'EOF'
ENV.816 path
SUB/ENV.816 path
T:/SUB/ENV.816 path
cd T:/SUB
ENV.816 path
../ENV.816 path
T:/ENV.816 path
cd T:/
ENV.816 parent
ENV.816 spawnvp
cd T:/WORK
T:/OOCC/BIN/CA65.816 -o ORDER.O ORDER.S
T:/OOCC/BIN/CA65.816 -t oodos -o HELLO.O HELLO.S
T:/OOCC/BIN/LD65.816 -t oodos -o HELLO.816 HELLO.O oodos.lib
HELLO.816
T:/FLAT/CA65.816 -o ORDER.O ORDER.S
T:/ENV.816 with OOCC_HOME=T:/ALT T:/OOCC/BIN/CA65.816 -o ORDER.O ORDER.S
T:/OOCC/BIN/CA65.816 --bogus
EOF
"$W/oofs" "$V" cp "$W/LIST.TXT" :/LIST.TXT

fail=0
bad() { echo "FAIL: $*"; fail=1; }
"$W/harness/oodosrun" "$OOE/$KIT" "$CARD" "$V" 4096 >"$OUT/com1.txt" 2>"$OUT/err.txt" ||
    { echo "FAIL: the harness"; tail -40 "$OUT/err.txt"; fail=1; }

# what RUN (a LIST.TXT line) said, its exit line left out
said() { awk -v r="run: $1" '$0 == r { on = 1; next } on && /^exit: / { exit } on' "$OUT/com1.txt"; }
# its exit line
ended() { awk -v r="run: $1" '$0 == r { on = 1; next } on && /^exit: / { print; exit }' "$OUT/com1.txt"; }
# expect RUN TEXT [EXIT]: RUN said TEXT (a line of it), and ended with EXIT (default: code 0)
expect() {
    if ! said "$1" | grep -qxF "$2"; then
        bad "$1: no line '$2'; it said:"
        said "$1" | sed 's/^/    /'
    fi
    e=$(ended "$1")
    [ "$e" = "exit: ${3:-code 0 how 0}" ] || bad "$1: '$e', not 'exit: ${3:-code 0 how 0}'"
}

if grep 'reached its bottom' "$OUT/err.txt"; then
    bad "a run's stack reached its bottom"
fi
# done0 RUN: RUN ended with code 0
done0() {
    e=$(ended "$1")
    [ "$e" = "exit: code 0 how 0" ] ||
        { bad "$1: '$e', not 'exit: code 0 how 0'; it said:"; said "$1" | sed 's/^/    /'; }
}

expect "ENV.816 path" "argv0: T:/ENV.816"
expect "SUB/ENV.816 path" "argv0: T:/SUB/ENV.816"
expect "T:/SUB/ENV.816 path" "argv0: T:/SUB/ENV.816"
expect "../ENV.816 path" "argv0: T:/ENV.816"
expect "T:/ENV.816 path" "argv0: T:/ENV.816"
# the bare name from SUB/ is SUB's copy (the second "ENV.816 path" run)
n=$(grep -c -x 'argv0: T:/SUB/ENV.816' "$OUT/com1.txt" || true)
[ "$n" = 3 ] ||
    bad "argv0: T:/SUB/ENV.816 said $n times, not 3 (by a relative path, by a full one, by a bare name in SUB)"
expect "ENV.816 parent" "env: parent: passed"
if grep -q '^FAIL: ' "$OUT/com1.txt"; then
    bad "env.c's checks:"
    grep '^FAIL: ' "$OUT/com1.txt" | sed 's/^/    /'
fi
# spawnvp's cases: CASE found WANT (the argv[0] its program said), or CASE none (nothing run: -1, ENOENT)
expect "ENV.816 spawnvp" "env: spawnvp: passed"
sp() {
    said "ENV.816 spawnvp" | awk -v c="spawnvp: $1" -v d="spawnvp: $1: " '
        $0 == c { on = 1; next } on && index($0, d) == 1 { print "=" substr($0, length(d) + 1); exit } on'
}
found() {
    g=$(sp "$1")
    w=$(printf 'argv0: %s\n=0' "$2")
    [ "$g" = "$w" ] || { bad "spawnvp $1: not $2; it said:"; printf '%s\n' "$g" | sed 's/^/    /'; }
}
none() {
    g=$(sp "$1")
    [ "$g" = "=-1 ENOENT" ] ||
        { bad "spawnvp $1: not -1 ENOENT with nothing run; it said:"; printf '%s\n' "$g" | sed 's/^/    /'; }
}
found later T:/P2/PROG.816
found order T:/P1/PROG.816
found order2 T:/P2/PROG.816
found typed T:/P2/PROG.816
found relative T:/REL/BIN/PROG.816
found relative2 T:/P2/PROG.816
found dotdot T:/P2/PROG.816
found dot T:/P1/PROG.816
found root T:/P2/PROG.816
found skipped T:/P2/PROG.816
found longest T:/P1/PROG.816
found toolong T:/P2/PROG.816
none unset
found unsetpath T:/P2/PROG.816
found unsetrel T:/P1/PROG.816
none empty
none noentry
none nothere
expect "T:/OOCC/BIN/CA65.816 -o ORDER.O ORDER.S" "order: OOCC"
done0 "T:/OOCC/BIN/CA65.816 -t oodos -o HELLO.O HELLO.S"
done0 "T:/OOCC/BIN/LD65.816 -t oodos -o HELLO.816 HELLO.O oodos.lib"
expect "HELLO.816" "hello from HELLO.816"
expect "T:/FLAT/CA65.816 -o ORDER.O ORDER.S" "order: FLAT"
expect "T:/ENV.816 with OOCC_HOME=T:/ALT T:/OOCC/BIN/CA65.816 -o ORDER.O ORDER.S" "order: ALT"
expect "T:/OOCC/BIN/CA65.816 --bogus" "ca65: Unknown option: --bogus" "code 1 how 0"

if [ "$fail" -eq 0 ]; then
    echo "env: argv[0] the program's full path 5 ways; getenv, setenv and unsetenv with a child and a grandchild;" \
        "spawnvp's search of PATH: order, relative entries, entries passed over, the longest path, PATH unset;" \
        "CA65.816 and LD65.816 found their folders by argv[0], BIN's parent and a flat folder, after OOCC_HOME"
else
    echo "env: FAILED"
fi
[ "$fail" -eq 0 ]

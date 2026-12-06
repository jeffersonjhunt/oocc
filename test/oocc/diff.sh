#!/bin/sh
# oocc: a random differential test of the native 65816 back end (plans/handoff/differential-test.md). For each of a
# fixed set of seeds, test/oocc/gen/gen.py writes a C program; it is compiled with cc65 --native816 without -O and
# with it, each build assembled, linked with lib/native816.lib and run in run816. Both builds must build, finish
# (exit below 128: run816 gives 254 for a hang, 255 for a crash) and agree: the same output and exit code. The
# program prints its checksum and returns its low 7 bits, so each build's exit must also match its own output.
# Anything else fails the suite; each failure's seed and reason are printed and its work folder is kept (the
# program as t.c, each build's .s, log, output) for a rerun.
#
# Its limits:
# - It compares oocc with itself, so it finds what -O (and anything else that differs between the two builds) gets
#   wrong, not what both get wrong. A reference from elsewhere is not used: the host's cc has a 32-bit int, and the
#   programs' signed overflow and shifts make the answer depend on int's width; the 6502 (-t sim6502, sim65) has
#   upstream's bugs (UPSTREAM-BUGS.md) and is no -O-free reference either.
# - The programs overflow signed arithmetic, which is undefined in C. Both builds are the same compiler, so they
#   must still agree: a difference that comes from the optimizer relying on that is a finding, not noise.
# - It covers what the generator writes (its header says what); no floating point, strings or recursion.
#
# Then the suite is shown to fail: a program whose output depends on __OPT__ (as if the two builds differed) must be
# reported as differing, and one with a branch out of reach must be reported as not assembling.
#
# Usage: test/oocc/diff.sh RUN816 BINDIR
# OOCC_DIFF_SEED: the first seed (default 1001); OOCC_DIFF_COUNT: how many seeds from it (default 5000);
# OOCC_DIFF_JOBS: programs at a time (default the CPU count). Needs python3 (the standard library only).
# The two builds' options are fixed here (none, and -O): OOCC_OPT isn't used.
set -e

if [ "$1" = "--one" ]; then
    # --one KEY: one program, a seed or a .c file, in W/KEY's name; its result, "ok" or why not, in W/res/NAME.
    # Called by the suite itself, through xargs; W, BIN, RUN816, R and H come from the environment.
    k=$2
    case "$k" in *.c) n=$(basename "$k" .c) ;; *) n=$k ;; esac
    d=$W/$n
    mkdir -p "$d"
    # the result, the folder's name left out of the messages quoted
    res() { echo "$*" | sed "s|$d/||g" >"$W/res/$n"; exit 0; }
    case "$k" in
        *.c) cp "$k" "$d/t.c" ;;
        *) python3 -I "$H/gen/gen.py" "$k" >"$d/t.c" 2>"$d/gen.log" ||
               res "the generator failed: $(tail -1 "$d/gen.log")" ;;
    esac
    for b in plain O; do
        o=; [ "$b" = O ] && o=-O
        "$BIN/cc65" --native816 $o -I "$R/include/native816" -o "$d/$b.s" "$d/t.c" >"$d/$b.log" 2>&1 ||
            res "$b: didn't compile: $(grep -m1 -i 'error' "$d/$b.log")"
        "$BIN/ca65" -o "$d/$b.o" "$d/$b.s" >>"$d/$b.log" 2>&1 ||
            res "$b: didn't assemble: $(grep -m1 -i 'error' "$d/$b.log")"
        "$BIN/ld65" -C "$R/lib/native816.cfg" -o "$d/$b.bin" "$d/$b.o" "$R/lib/native816.lib" >>"$d/$b.log" 2>&1 ||
            res "$b: didn't link: $(grep -m1 -i 'error' "$d/$b.log")"
        set +e
        (cd "$d" && "$RUN816" -x 200000000 "$b.bin" </dev/null >"$b.out" 2>"$b.err")
        rc=$?
        set -e
        echo "$rc" >"$d/$b.rc"
        [ "$rc" -lt 128 ] || res "$b: exit $rc (254 a hang, 255 a crash)"
        # its exit is its checksum's low 7 bits, the output's last line
        ck=$(tail -1 "$d/$b.out")
        case "$ck" in ''|*[!0-9a-f]*) res "$b: no checksum in its output" ;; esac
        [ $((0x$ck & 0x7F)) -eq "$rc" ] || res "$b: exit $rc, but its output says $ck"
    done
    cmp -s "$d/plain.out" "$d/O.out" && cmp -s "$d/plain.rc" "$d/O.rc" ||
        res "the builds differ: without -O exit $(cat "$d/plain.rc") output $(tail -1 "$d/plain.out")," \
            "with -O exit $(cat "$d/O.rc") output $(tail -1 "$d/O.out")"
    rm -rf "$d"
    res ok
fi

[ $# -eq 2 ] || { echo "usage: $0 RUN816 BINDIR" >&2; exit 2; }
RUN816=$1
# absolute, as the runs are made from each program's folder (a bare name is looked up in PATH)
case "$RUN816" in */*) RUN816=$(cd "$(dirname "$RUN816")" && pwd)/$(basename "$RUN816") ;; esac
BIN=$(cd "$2" && pwd)
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../.." && pwd)
[ -f "$R/lib/native816.lib" ] && [ -f "$R/lib/native816.cfg" ] ||
    { echo "no lib/native816.lib: build it with make -C libsrc native816" >&2; exit 2; }
command -v python3 >/dev/null || { echo "no python3: the generator needs it" >&2; exit 2; }
FIRST=${OOCC_DIFF_SEED:-1001}
COUNT=${OOCC_DIFF_COUNT:-5000}
JOBS=${OOCC_DIFF_JOBS:-$(nproc 2>/dev/null || echo 2)}
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-diff.XXXXXX")
mkdir "$W/res" "$W/mf"
export W BIN RUN816 R H

# The must-fail programs: output that depends on -O, and a branch out of reach
cat >"$W/mf/optdiffers.c" <<'EOF'
#include <stdio.h>
int main(void)
{
#ifdef __OPT__
    printf("%lx\n", 0x5aUL);
    return 0x5a;
#else
    printf("%lx\n", 0x25UL);
    return 0x25;
#endif
}
EOF
cat >"$W/mf/noassemble.c" <<'EOF'
int main(void)
{
    __asm__ ("bne $123456");
    return 0;
}
EOF

i=0
while [ "$i" -lt "$COUNT" ]; do
    echo $((FIRST + i))
    i=$((i + 1))
done >"$W/seeds"
echo "$W/mf/optdiffers.c" >>"$W/seeds"
echo "$W/mf/noassemble.c" >>"$W/seeds"
xargs -P "$JOBS" -n 1 sh "$H/diff.sh" --one <"$W/seeds" || true

agreed=0
failed=0
no() { echo "$1"; failed=$((failed + 1)); }
i=0
while [ "$i" -lt "$COUNT" ]; do
    s=$((FIRST + i))
    i=$((i + 1))
    r=$(cat "$W/res/$s" 2>/dev/null || echo "no result")
    if [ "$r" = ok ]; then agreed=$((agreed + 1)); else no "seed $s: $r (kept: $W/$s)"; fi
done
case "$(cat "$W/res/optdiffers" 2>/dev/null)" in
    "the builds differ"*) ;;
    *) no "a program whose output depends on -O wasn't reported as differing: $(cat "$W/res/optdiffers" 2>/dev/null)" ;;
esac
case "$(cat "$W/res/noassemble" 2>/dev/null)" in
    "plain: didn't assemble"*) ;;
    *) no "a program with a branch out of reach wasn't reported as not assembling:" \
           "$(cat "$W/res/noassemble" 2>/dev/null)" ;;
esac
[ "$agreed" -gt 0 ] || no "no program agreed"

if [ "$failed" -eq 0 ]; then rm -rf "$W"; else echo "kept: $W (a seed's program: python3 -I $H/gen/gen.py SEED)"; fi
echo "native 65816 differential: $agreed agreed, $failed failed (seeds $FIRST-$((FIRST + COUNT - 1)))"
[ "$failed" -eq 0 ]

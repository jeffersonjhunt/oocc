#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc: a random differential test of the native 65816 back end (plans/handoff/differential-test.md). For each of a
# fixed set of seeds, test/oocc/gen/gen.py writes a C program; it is compiled with cc65 --native816 without -O and
# with it, each build assembled, linked with lib/native816.lib and run in run816. Both builds must build, finish
# (exit below 128: run816 gives 254 for a hang, 255 for a crash) and agree: the same stdout, stderr and exit code.
# The program prints its checksum and returns its low 7 bits, so each build's exit must also match its own output.
# Anything else fails the suite; each failure's seed and reason are printed and its work folder is kept (the
# program as t.c, each build's .s, log, output) for a rerun. Both builds are always built, so when one doesn't
# build the folder still has the other's files; the reason says which didn't (plain, -O or both).
#
# Its limits:
# - It compares oocc with itself, so it finds what -O (and anything else that differs between the two builds) gets
#   wrong, not what both get wrong. A reference from elsewhere is not used: the host's cc has a 32-bit int, and the
#   programs' signed overflow and shifts make the answer depend on int's width; the 6502 (-t sim6502, sim65) has
#   upstream's bugs (UPSTREAM-BUGS.md) and is no -O-free reference either.
# - The programs overflow signed arithmetic, which is undefined in C. Both builds are the same compiler, so they
#   must still agree: a difference that comes from the optimizer relying on that is a finding, not noise.
# - It covers what the generator writes (its header says what); no floating point, strings or recursion.
# - Each build has 1,000,000,000 cycles; one still running then is a hang. A few programs are long: promote seed
#   782277 runs about 473,000,000 (plans/upstream-three.md, the owner's answer on the long program).
# A program that doesn't build, with -O or without, is a failure for any seed, with no "known bug" exception
# (plans/upstream-three.md, the owner's answer 2).
#
# Part of the seeds are run again as the generator's "promote" programs (plans/r0-loop.md, review F1): static
# arrays and no char types, so that -O's PromoteSlots and the steps after it (and RegTrack, step 1 of the r0 stage)
# act on them, which they mostly can't on the default's. Each is checked the same way, and at least half of them
# must have a function whose -O build keeps values in r4-r7 (a STY to one, as the restore makes), or the suite fails:
# the mode no longer reaches the pass. (Not checked when OOCC_OPT816_OFF turns PromoteSlots off.)
#
# Then the suite is shown to fail: a program whose output depends on __OPT__ (as if the two builds differed) and one
# whose stderr alone does must be reported as differing, and one with a branch out of reach as not assembling.
#
# Usage: test/oocc/diff.sh RUN816 BINDIR
# OOCC_DIFF_SEED: the first seed (default 1001); OOCC_DIFF_COUNT: how many seeds from it, above 0 (default 2000);
# OOCC_DIFF_PCOUNT: how many of those seeds, from the first, again as "promote" programs (default half of
# OOCC_DIFF_COUNT, rounded up; 0 for none); OOCC_DIFF_JOBS: programs at a time (default the CPU count). Needs python3 (the standard library only).
# The default's run time (2026-12-06): 11-17 s on the arm64 machine (16 cores), 89 s on the x86-64 host (4 cores);
# with the promote programs (2026-12-07), about 20 s on the arm64 machine.
# The two builds' options are fixed here (none, and -O): OOCC_OPT isn't used.
set -e
# OOCC_MODEL: the data model (C4(c), spec/abi-65816.md section 9): small, the default, or large, which compiles
# with --data-model large and links lib/native816-large.lib by native816-large.cfg
case ${OOCC_MODEL:-small} in
    small) MODEL= ; LIBNAME=native816 ;;
    large) MODEL="--data-model large" ; LIBNAME=native816-large ;;
    *) echo "$0: OOCC_MODEL is small or large, not '$OOCC_MODEL'" >&2; exit 2 ;;
esac

if [ "$1" = "--one" ]; then
    # --one KEY: one program, a seed, pSEED (the seed's "promote" program) or a .c file, in W/KEY's name; its result, "ok" or why not, in W/res/NAME.
    # Called by the suite itself, through xargs; W, BIN, RUN816, R and H come from the environment.
    : "${W:?--one is the suite's own entry: W, the work folder, isn't set}"
    k=$2
    case "$k" in *.c) n=$(basename "$k" .c) ;; *) n=$k ;; esac
    d=$W/$n
    mkdir -p "$d"
    # the result, the folder's name left out of the messages quoted
    res() { echo "$*" | sed "s|$d/||g" >"$W/res/$n"; exit 0; }
    case "$k" in
        *.c) cp "$k" "$d/t.c" ;;
        p*) python3 -I "$H/gen/gen.py" "${k#p}" promote >"$d/t.c" 2>"$d/gen.log" ||
               res "the generator failed: $(tail -1 "$d/gen.log")" ;;
        *) python3 -I "$H/gen/gen.py" "$k" >"$d/t.c" 2>"$d/gen.log" ||
               res "the generator failed: $(tail -1 "$d/gen.log")" ;;
    esac
    # build B: 0 if build B (plain or O) compiled, assembled and linked; else why not, in d/B.why
    build() {
        o=; [ "$1" = O ] && o=-O
        if ! "$BIN/cc65" --native816 $MODEL $o -I "$R/include/native816" -o "$d/$1.s" "$d/t.c" >"$d/$1.log" 2>&1; then
            echo "didn't compile: $(grep -m1 -i 'error' "$d/$1.log")" >"$d/$1.why"
        elif ! "$BIN/ca65" -o "$d/$1.o" "$d/$1.s" >>"$d/$1.log" 2>&1; then
            echo "didn't assemble: $(grep -m1 -i 'error' "$d/$1.log")" >"$d/$1.why"
        elif ! "$BIN/ld65" -C "$R/lib/$LIBNAME.cfg" -o "$d/$1.bin" "$d/$1.o" "$R/lib/$LIBNAME.lib" \
                >>"$d/$1.log" 2>&1; then
            echo "didn't link: $(grep -m1 -i 'error' "$d/$1.log")" >"$d/$1.why"
        else
            return 0
        fi
        return 1
    }
    # both built, whatever the first did, so a kept folder has both builds' files
    bad=
    build plain || bad=plain
    build O || bad="${bad:+$bad }O"
    case "$bad" in
        "plain O") res "didn't build (both): plain: $(cat "$d/plain.why"); -O: $(cat "$d/O.why")" ;;
        plain) res "didn't build (plain): $(cat "$d/plain.why")" ;;
        O) res "didn't build (-O): $(cat "$d/O.why")" ;;
    esac
    for b in plain O; do
        set +e
        (cd "$d" && "$RUN816" -x 1000000000 "$b.bin" </dev/null >"$b.out" 2>"$b.err")
        echo "$?" >"$d/$b.rc"
        set -e
    done
    for b in plain O; do
        rc=$(cat "$d/$b.rc")
        l=$b; [ "$b" = O ] && l=-O
        [ "$rc" -lt 128 ] || res "$l: exit $rc (254 a hang, 255 a crash)"
        # its exit is its checksum's low 7 bits, the output's last line
        ck=$(tail -1 "$d/$b.out")
        case "$ck" in ''|*[!0-9a-f]*) res "$l: no checksum in its output" ;; esac
        [ $((0x$ck & 0x7F)) -eq "$rc" ] || res "$l: exit $rc, but its output says $ck"
    done
    what=
    cmp -s "$d/plain.out" "$d/O.out" || what="stdout"
    cmp -s "$d/plain.err" "$d/O.err" || what="${what:+$what, }stderr"
    cmp -s "$d/plain.rc" "$d/O.rc" || what="${what:+$what, }exit"
    [ -z "$what" ] ||
        res "the builds differ ($what): without -O exit $(cat "$d/plain.rc") output $(tail -1 "$d/plain.out")," \
            "with -O exit $(cat "$d/O.rc") output $(tail -1 "$d/O.out")"
    # a "promote" program's -O build: whether a function kept values in r4-r7
    case "$k" in
        p*) if grep -q 'sty[[:space:]]*r[4-7]' "$d/O.s"; then rm -rf "$d"; res "ok promoted"; fi ;;
    esac
    rm -rf "$d"
    res ok
fi

usage() {
    echo "usage: $0 RUN816 BINDIR (OOCC_DIFF_SEED, OOCC_DIFF_COUNT > 0 and OOCC_DIFF_JOBS decimal)" >&2
    exit 2
}
[ $# -eq 2 ] || usage
RUN816=$1
# absolute, as the runs are made from each program's folder (a bare name is looked up in PATH)
case "$RUN816" in */*) RUN816=$(cd "$(dirname "$RUN816")" && pwd)/$(basename "$RUN816") ;; esac
BIN=$(cd "$2" && pwd)
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../.." && pwd)
[ -f "$R/lib/$LIBNAME.lib" ] && [ -f "$R/lib/$LIBNAME.cfg" ] ||
    { echo "no lib/$LIBNAME.lib: build it with make -C libsrc native816" >&2; exit 2; }
command -v python3 >/dev/null || { echo "no python3: the generator needs it" >&2; exit 2; }
FIRST=${OOCC_DIFF_SEED:-1001}
COUNT=${OOCC_DIFF_COUNT:-2000}
JOBS=${OOCC_DIFF_JOBS:-$(nproc 2>/dev/null || echo 2)}
for v in "$FIRST" "$COUNT" "$JOBS"; do
    case "$v" in ''|*[!0-9]*) usage ;; esac
done
[ "$COUNT" -gt 0 ] || usage
PCOUNT=${OOCC_DIFF_PCOUNT:-$(((COUNT + 1) / 2))}
case "$PCOUNT" in ''|*[!0-9]*) usage ;; esac
[ "$PCOUNT" -le "$COUNT" ] || PCOUNT=$COUNT
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-diff.XXXXXX")
mkdir "$W/res" "$W/mf"
export W BIN RUN816 R H

# The must-fail programs: output that depends on -O, stderr that does, and a branch out of reach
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
cat >"$W/mf/errdiffers.c" <<'EOF'
#include <stdio.h>
int main(void)
{
#ifdef __OPT__
    fputs("only with -O\n", stderr);
#endif
    printf("%lx\n", 0x25UL);
    return 0x25;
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
i=0
while [ "$i" -lt "$PCOUNT" ]; do
    echo "p$((FIRST + i))"
    i=$((i + 1))
done >>"$W/seeds"
echo "$W/mf/optdiffers.c" >>"$W/seeds"
echo "$W/mf/errdiffers.c" >>"$W/seeds"
echo "$W/mf/noassemble.c" >>"$W/seeds"
xargs -P "$JOBS" -n 1 sh "$H/diff.sh" --one <"$W/seeds" || true

agreed=0
failed=0
no() { echo "$*"; failed=$((failed + 1)); }
i=0
while [ "$i" -lt "$COUNT" ]; do
    s=$((FIRST + i))
    i=$((i + 1))
    r=$(cat "$W/res/$s" 2>/dev/null || echo "no result")
    if [ "$r" = ok ]; then agreed=$((agreed + 1)); else no "seed $s: $r (kept: $W/$s)"; fi
done
pagreed=0
promoted=0
i=0
while [ "$i" -lt "$PCOUNT" ]; do
    s=p$((FIRST + i))
    i=$((i + 1))
    r=$(cat "$W/res/$s" 2>/dev/null || echo "no result")
    case "$r" in
        "ok promoted") pagreed=$((pagreed + 1)); promoted=$((promoted + 1)) ;;
        ok) pagreed=$((pagreed + 1)) ;;
        *) no "seed $s (promote): $r (kept: $W/$s; python3 -I $H/gen/gen.py ${s#p} promote)" ;;
    esac
done
case "${OOCC_OPT816_OFF:-}" in
    *PromoteSlots*) ;;
    *) [ $((promoted * 2)) -ge "$PCOUNT" ] ||
           no "only $promoted of $PCOUNT promote programs kept values in r4-r7 with -O: the mode doesn't reach the pass" ;;
esac
case "$(cat "$W/res/optdiffers" 2>/dev/null)" in
    "the builds differ (stdout, exit)"*) ;;
    *) no "a program whose output depends on -O wasn't reported as differing:" \
           "$(cat "$W/res/optdiffers" 2>/dev/null)" ;;
esac
case "$(cat "$W/res/errdiffers" 2>/dev/null)" in
    "the builds differ (stderr)"*) ;;
    *) no "a program whose stderr depends on -O wasn't reported as differing:" \
           "$(cat "$W/res/errdiffers" 2>/dev/null)" ;;
esac
case "$(cat "$W/res/noassemble" 2>/dev/null)" in
    "didn't build (both): plain: didn't assemble"*) ;;
    *) no "a program with a branch out of reach wasn't reported as not assembling:" \
           "$(cat "$W/res/noassemble" 2>/dev/null)" ;;
esac
[ "$agreed" -gt 0 ] || no "no program agreed"

if [ "$failed" -eq 0 ]; then rm -rf "$W"; else echo "kept: $W (a seed's program: python3 -I $H/gen/gen.py SEED)"; fi
echo "native 65816 differential: $agreed agreed, $failed failed (seeds $FIRST-$((FIRST + COUNT - 1)));" \
    "promote: $pagreed agreed, $promoted of them promoted (seeds $FIRST-$((FIRST + PCOUNT - 1)))"
[ "$failed" -eq 0 ]

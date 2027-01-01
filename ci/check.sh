#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc's CI: the committed HEAD, exported to local disk and checked as upstream's Linux CI checks it, plus oocc's
# own checks. Exit 0 only if every step passed.
#
# Usage: ci/check.sh [changed [BASE] [--list] | NAME...] [-j N] [--keep]
#   changed  only the steps HEAD's changes choose (ci/test-map.txt, by ci/test_map.py; every step, for a change
#            to this script): the paths that differ, as committed, from the merge base of BASE (default
#            origin/main, fetched first: a local main is often far behind; if the fetch fails, origin/main as
#            last fetched, and with no origin/main, the local main, and it says so) and HEAD. --list stops
#            once the steps are chosen: nothing is exported, built or run. Uncommitted changes are not checked, nor do they choose anything. It needs
#            this repository's history, so it runs at a desk only: a job's clone has none. The quick
#            steps always run: the map's own check, checkstyle, sorted, bin with -Werror, the banner check,
#            changelog_gather, the CHANGELOG check's test, and (changed alone) the CHANGELOG check, that HEAD adds
#            no entry to CHANGELOG.md but a release's.
#   NAME...  only the steps these names choose, with the quick steps: the map's names (ci/test-map.txt: a group, a
#            suite, NAME@MODEL, run816, profile; none, the quick steps alone; full, everything), as `changed --list`
#            prints them on its `chosen:` line. It needs no history, so it runs where there is none: a job on the
#            fleet's Actions runner, whose clone is one commit (oocc issue 256; tools/builder/README.md). Whoever starts
#            the run names the steps, from `ci/check.sh changed --list` at a desk. A name the map does not know is an
#            error (exit 2: nothing is run), never a skip. NAME:MODEL is NAME@MODEL: the runner's workflow takes no `@`
#            in the words it passes on. The CHANGELOG check is NOT run: it compares with the merge
#            base, so it stays `changed`'s, at a desk; the run's last lines say so.
#   -j N     parallel jobs (default: the CPU count, or the job's cap below it: ci/cores.sh)
#   --keep   keep the export afterwards (default: removed on success)
#
# With no mode and no name, everything (a release, a commit offered to oodos as a pin): the gate's on the runner
# (x86-64), and at a release the coordinator's at the desk too (arm64: oocc issue 286).
#
# It checks what is committed, not the working tree. It exports to local disk because some host mounts lie: on a
# Docker Desktop `fakeowner` mount, `test -x` is true for every file, and upstream's noexec style check then fails
# on every source file.
#
# The first steps are those of cc65's CI workflow (its .github/workflows/build-on-pull-request.yml, which oocc no
# longer carries) that still apply: its style checks, ci/style's (make checkstyle, sorted), and bin. Its 6502 steps
# (the 6502 libraries, src's tests, util, checksp, `make test` on sim65, samples, targettest) went with what they
# built and ran (plans/clean-fork.md, unit 2). Then oocc's: the banner (ci/check-banner.sh), the assembler's and
# linker's tests (test/asm), and the 65816 runner built (ci/run816.sh) and its self-test (ci/check-run816.sh).
#
# A step the changes can choose is `when GROUP SUITE COMMAND...`: it runs if everything does, or the changes chose
# its group (asm, native, diff, oo2, oodos, oodos-suites) or its suite (a test folder's own). A step of a model's
# runs names its model in its command, OOCC_MODEL=medium or OOCC_MODEL=large: the map's NAME chooses it in every
# model, and NAME@MODEL in that model alone (ci/test-map.txt). A step with no OOCC_MODEL (asm, OODOS's) is in no
# model's runs. ci/test_map.py reads these lines for the names the map may use, NAME@MODEL among them.

set -e
. "$(dirname "$0")/cores.sh"
J=$(cores)
KEEP=0
MODE=all
BASE=
LIST=0
NAMES=
usage() { echo "usage: $0 [changed [BASE] [--list] | NAME...] [-j N] [--keep]" >&2; exit 2; }
while [ $# -gt 0 ]; do
    case $1 in
        changed)
            [ "$MODE" = all ] || usage
            MODE=changed; shift
            case ${1:-} in "" | -*) ;; *) BASE=$1; shift ;; esac ;;
        -j) J=$2; shift 2 ;;
        --keep) KEEP=1; shift ;;
        --list) [ "$MODE" = changed ] || usage; LIST=1; shift ;;
        -*) usage ;;
        *) [ "$MODE" != changed ] || usage; MODE=steps; NAMES="$NAMES $1"; shift ;;
    esac
done

ROOT=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
SHA=$(git -C "$ROOT" rev-parse --short HEAD)

# changed: what HEAD's changes choose, before anything is built
CHOSEN=
FULL=0
if [ "$MODE" = changed ]; then
    if [ -z "$BASE" ]; then
        # Gitea's main as it is now: a local main is often far behind, and then nearly every path differs.
        if GIT_TERMINAL_PROMPT=0 git -C "$ROOT" fetch -q origin main </dev/null 2>/dev/null; then
            BASE=origin/main
            echo "oocc ci changed: origin/main fetched now"
        elif git -C "$ROOT" rev-parse -q --verify refs/remotes/origin/main >/dev/null; then
            BASE=origin/main
            echo "oocc ci changed: could not fetch origin (offline?): origin/main as last fetched"
        else
            BASE=main
            echo "oocc ci changed: no origin/main here: comparing with the local main, which may be behind"
        fi
    fi
    AT=$(git -C "$ROOT" rev-parse --short=9 "$BASE^{commit}")
    echo "oocc ci changed: HEAD ($SHA) as committed, against $BASE ($AT)'s merge base; uncommitted changes are not checked"
    [ -z "$(git -C "$ROOT" status --porcelain)" ] ||
        echo "  (the working tree has uncommitted changes: commit them to check them)"
    out=$(python3 -I "$ROOT/ci/test_map.py" select "$BASE" --commit HEAD --map HEAD) || exit 1
    CHOSEN=$(echo "$out" | sed -n 's/^steps *//p')
    echo "oocc ci changed: chosen: ${CHOSEN:-none (the quick steps only)}"
    case " $CHOSEN " in *" full "*) FULL=1; echo "oocc ci changed: full: every step, as with no argument" ;; esac
    [ "$LIST" = 0 ] || exit 0
fi
# steps: the names given, each one of the map's (ci/test_map.py names: an unknown one is refused, nothing is run)
if [ "$MODE" = steps ]; then
    # shellcheck disable=SC2086 # NAMES is words
    out=$(python3 -I "$ROOT/ci/test_map.py" names $(echo "$NAMES" | tr : @)) || exit 2
    CHOSEN=$(echo "$out" | sed -n 's/^steps *//p')
    echo "oocc ci steps: HEAD ($SHA) as committed; the steps were named, not chosen here: ${CHOSEN:-none (the quick steps only)}"
    echo "oocc ci steps: NOT run: the CHANGELOG check (ci/check-changelog.sh), which needs the merge base: it is \`ci/check.sh changed\`'s, at a desk"
    case " $CHOSEN " in *" full "*) FULL=1; echo "oocc ci steps: full: every step, as with no argument" ;; esac
fi
# wants NAME: everything is run, or the changes chose NAME. any NAME...: wants one of them.
# (NAME chosen in any model, NAME@MODEL, counts too.) wants_in MODEL NAME: everything is run, or the changes chose NAME
# in every model or in MODEL (NAME@MODEL). any_in MODEL NAME...: wants_in one of them.
wants() {
    [ "$MODE" = all ] || [ "$FULL" = 1 ] && return 0
    case " $CHOSEN " in *" $1 "* | *" $1@"*) return 0 ;; *) return 1 ;; esac
}
any() {
    for n in "$@"; do wants "$n" && return 0; done
    return 1
}
wants_in() {
    [ "$MODE" = all ] || [ "$FULL" = 1 ] && return 0
    case " $CHOSEN " in *" $2 "* | *" $2@$1 "*) return 0 ;; *) return 1 ;; esac
}
any_in() {
    m=$1; shift
    for n in "$@"; do wants_in "$m" "$n" && return 0; done
    return 1
}
# when GROUP SUITE COMMAND...: the step, if GROUP or SUITE is wanted, in the step's model (its OOCC_MODEL=) if it
# has one. section TEXT [MODEL] NAME...: a heading, if any is (in MODEL, medium or large, if given).
when() {
    g=$1 s=$2; shift 2
    wm=
    for a in "$@"; do case $a in OOCC_MODEL=*) wm=${a#OOCC_MODEL=} ;; esac; done
    if [ -n "$wm" ]; then
        if any_in "$wm" "$g" "$s"; then step "$@"; fi
    elif any "$g" "$s"; then
        step "$@"
    fi
}
section() {
    t=$1; shift
    case $1 in
        medium | large) sm=$1; shift; if any_in "$sm" "$@"; then echo "=== $t ($(date +%T))"; fi ;;
        *) if any "$@"; then echo "=== $t ($(date +%T))"; fi ;;
    esac
}

# Where run816.sh clones ooe-6502 from, and fetch-pin.sh oodos, oofs and ooap (C2; C6(a)'s test/oodos too): the export
# has no origin to derive them from, so derive them here, each only if it isn't given. From origin's address; and
# where there is no origin, in a job on the fleet's runner (its clone is a new repository with no remote), from the
# job's own server and repository, GITHUB_SERVER_URL and GITHUB_REPOSITORY, which the runner gives every step: the
# siblings are the same owner's there. No address is written here, and no login is used.
sib() {
    if o=$(git -C "$ROOT" remote get-url origin 2>/dev/null); then
        echo "$o" | sed "s#/oocc\(\.git\)*\$#/$1.git#"
    elif [ -n "${GITHUB_SERVER_URL:-}" ] && [ -n "${GITHUB_REPOSITORY:-}" ]; then
        echo "$GITHUB_SERVER_URL/${GITHUB_REPOSITORY%/*}/$1.git"
    else
        echo "ci/check.sh: no remote origin and no GITHUB_SERVER_URL and GITHUB_REPOSITORY (a job's): set $2" >&2
        return 1
    fi
}
[ -n "$OOE6502_URL" ] || OOE6502_URL=$(sib ooe-6502 OOE6502_URL)
[ -n "$OODOS_URL" ] || OODOS_URL=$(sib oodos OODOS_URL)
[ -n "$OOFS_URL" ] || OOFS_URL=$(sib oofs OOFS_URL)
# (ooap's, for test/oodos/ooap.sh alone, is optional: empty where there is no origin to find it by)
[ -n "$OOAP_URL" ] || OOAP_URL=$(sib ooap OOAP_URL 2>/dev/null) || OOAP_URL=
export OOE6502_URL OODOS_URL OOFS_URL
[ -z "$OOAP_URL" ] || export OOAP_URL
DIR=$(mktemp -d "${TMPDIR:-/tmp}/oocc-ci-$SHA.XXXXXX")
git -C "$ROOT" archive HEAD | tar -x -C "$DIR"
cd "$DIR"

echo "oocc ci: $SHA on $(uname -m) ($(hostname)), $(cc --version | head -1), -j$J, in $DIR"
# Each step's seconds, printed at the end, pass or fail (plans/testing-after-1.0.md, answer 5): "label seconds, ...",
# the label the command less its plumbing (env, sh, python3, a last bin, test/, .sh, the runner), the model and -O
# after it, and the total since the export. NOW is the step running, ST when it started.
T0=$(date +%s)
TIMES=
NOW=
step() {
    echo "=== $* ($(date +%T))"
    step_label "$@"
    ST=$(date +%s)
    "$@"
    step_done
}
step_label() {
    NOW=
    m=
    i=0
    for a in "$@"; do
        i=$((i + 1))
        [ "$i.$a" != "$#.bin" ] || continue
        case $a in
            env | sh | python3 | -I | QUIET=1 | -j* | USER_CFLAGS=* | BUILD_ID=* | OOCC_OPT= | "$RUN816") continue ;;
            OOCC_MODEL=* | OOCC_OPT=*) m="$m ${a#*=}"; continue ;;
            "$ROOT"/*) a=${a#"$ROOT"/} ;;
        esac
        a=${a#test/}
        NOW="$NOW ${a%.sh}"
    done
    NOW=${NOW# }$m
}
step_done() {
    TIMES="$TIMES, $NOW $(($(date +%s) - ST))"
    NOW=
}
step_times() {
    l=${TIMES#, }
    [ -z "$NOW" ] || l="${l:+$l, }$NOW $(($(date +%s) - ST)) (failed)"
    echo "=== step times, seconds: ${l:-none}; total $(($(date +%s) - T0))" | fold -s -w 120
}
TIMED=0
trap '[ "$TIMED" = 1 ] || step_times' EXIT
# The first run of the native suites is unoptimised whatever the caller has set; the second sets -O. Either way
# they link the library as built above, with -O (libsrc/Makefile): no unoptimised library is built
unset OOCC_OPT
# An export has no .git: give the build the commit, so the banners name it.
B="BUILD_ID=Git $SHA"

# the map's own check (ci/test-map.txt against HEAD's paths and this script's steps), in both modes
step python3 -I "$ROOT/ci/test_map.py" check --commit HEAD
step make -j"$J" checkstyle
step make -j"$J" sorted
step make -j"$J" bin USER_CFLAGS=-Werror QUIET=1 "$B"
step sh ci/check-banner.sh bin
# changelog_gather (oocc#237): the release's tools/changelog.sh on fixed fragments; the CHANGELOG check's own test, in
# a scratch repository; and, on a branch, that check: no entry added to CHANGELOG.md but under a new release's heading,
# against BASE's merge base (it needs the history, so changed alone; by $ROOT's path, as the export has no .git)
step sh test/changelog/gather.sh
step sh test/changelog/check.sh
# the gate's workflow on the fleet's runner (oocc issue 256): it is the sdlc gate scaffold's text, and it, the builder
# image's Dockerfile and the runbook name nothing private
step python3 -I test/gate/test_gate.py
[ "$MODE" != changed ] || step sh "$ROOT/ci/check-changelog.sh" "$BASE"
# oocc#123 (design revision 3's T1): a cc65 built where long is 32 bits, as CC65.816's is, compiles the corpus as
# this one does; in a linux/386 container (Docker, through the host's socket: nothing installed, nothing mounted)
when native ilp32 sh ci/ilp32.sh bin
# ca65 and ld65 for the 6502, 65C02, W65C02 and 65816: cc65's tests that need no sim65
when asm asm make -C test/asm QUIET=1
# SOURCE_DATE_EPOCH (oocc#106): the same sources compiled, assembled, archived and linked twice, the same bytes
when asm sourcedate sh test/asm/sourcedate.sh bin
# ld65's SELECTORS feature (oocc#117): two modules and a library member's selectors, against the check's own working
when asm selectors python3 -I test/asm/selectors/check.py bin testwrk/asm/selectors
# the profile reports' tests (util/profile, doc/guide/profile.md): Python, no build
if any profile; then
    step python3 -I util/profile/test/test_ooprof.py
fi
# run816, for the steps that run programs on it (and for a change to run816 itself)
if any run816 native diff run val ooclib ref misc large free irq split; then
    echo "=== the 65816 runner ($(date +%T))"
    NOW=ci/run816
    ST=$(date +%s)
    RUN816=$(sh ci/run816.sh "$DIR/build-run816")
    step_done
    step sh ci/check-run816.sh "$RUN816" bin
fi
# the native libraries, for every step but test/asm's and run816's
native_lib() {
    [ "$MODE" = all ] && return 0
    for n in $CHOSEN; do
        case $n in asm | run816 | profile) ;; *) return 0 ;; esac
    done
    return 1
}
if native_lib; then
    step make lib QUIET=1
fi
# MEDIUM's runs (the default model, OOCC_MODEL=medium), then the OO-2's and OODOS's, then MEDIUM's again with -O, then
# LARGE's, plain and -O
section "MEDIUM: OOCC_MODEL=medium" medium native run val ooclib ref misc free irq split muldiv diff
when native run env OOCC_MODEL=medium sh test/oocc/run.sh "$RUN816" bin
when native val env OOCC_MODEL=medium sh test/oocc/val.sh "$RUN816" bin
when native ooclib env OOCC_MODEL=medium sh test/oocc/ooclib.sh "$RUN816" bin
when native ref env OOCC_MODEL=medium sh test/oocc/ref.sh "$RUN816" bin
when native misc env OOCC_MODEL=medium sh test/oocc/misc.sh "$RUN816" bin
# the freestanding library, for an image with no crt0: its imports, and it under run816, interrupted too
# (plans/oodos-kernel-asks.md)
when native free env OOCC_MODEL=medium sh test/oocc/free/link.sh bin
when native free env OOCC_MODEL=medium sh test/oocc/free/run.sh "$RUN816" bin
# an interrupt handler with its own direct page, interrupting code that keeps values in r4-r7 (plans/r0-loop.md)
when native irq env OOCC_MODEL=medium sh test/oocc/irq/run.sh "$RUN816" bin
# a file with more code than a bank, split across banks (plans/code-split.md)
when native split env OOCC_MODEL=medium sh test/oocc/split.sh "$RUN816" bin
# -muldiv (oocc#293): the NorthBridge's multiply and divide unit against the software helpers, under run816 --chipset
when native muldiv env OOCC_MODEL=medium sh test/oocc/muldiv/run.sh "$RUN816" bin
# -O against no -O over generated programs: it builds both ways itself, so it isn't run again below
when diff diff env OOCC_MODEL=medium sh test/oocc/diff.sh "$RUN816" bin
section "the OO-2 under its ROM monitor (C2), MEDIUM" medium oo2 oo2-lib oo2-s1
when oo2 oo2-lib env OOCC_MODEL=medium sh test/oo2/lib.sh bin
when oo2 oo2-s1 env OOCC_MODEL=medium sh test/oo2/s1.sh bin
section "OODOS 2.x's programs, cl65 -t oodos (C6(a), C6(b))" oodos oodos-ld65 oodos-run oodos-osh oodos-asm oodos-cc oodos-prof \
    oodos-ooap oodos-sixel oodos-env oodos-threads oodos-suites
when oodos oodos-ld65 sh test/oodos/ld65.sh bin
when oodos oodos-run sh test/oodos/run.sh bin
# <ooap.h> (oocc#140): ooap's test vectors through the library with the OO-AP fitted, and a program that needs the card
# with it held by another and with none
when oodos oodos-ooap sh test/oodos/ooap.sh bin
# <sixel.h> (oocc#143): sixel images written on the OO-2, decoded on the host by sixel2png and read from the screen's
# layer 1, pixel for pixel
when oodos oodos-sixel sh test/oodos/sixel.sh bin
# argv[0], getenv, setenv and unsetenv (oocc#158) on OODOS 2.14, and CA65.816 and LD65.816 finding their folders from
# argv[0]
when oodos oodos-env sh test/oodos/env.sh bin
# CC65.816, CA65.816 and LD65.816 finding SYSTEM:/System/Library by default (oocc#276): a program built on the card in
# three steps with no paths, and run
when oodos oodos-env sh test/oodos/lib.sh bin
# C11's threads and the thread-safe library (oocc#254), the threads design's tests 13 to 15, on OODOS 2.17's beta card
# (test/oodos/threads-card.pin), one CPU; and -muldiv's on two CPUs on kit oo2/0.17's machine, and its start-up check on
# kit oo2/0.16's (oocc#293)
when oodos oodos-threads sh test/oodos/threads.sh bin
# <oodos.h> beside the pinned oodos's os.h (plans/oodos-kernel-asks.md)
when oodos oodos-osh sh test/oodos/osh.sh bin
# ca65 and ld65 as OODOS programs (1.5 unit 9) running test/asm's commands, against the host's tools: a subset, about
# 2 minutes on 16 CPUs; OOCC_OODOS_ASM=all runs the whole (about 9 minutes there)
when oodos oodos-asm env OOCC_OODOS_ASM=subset sh test/oodos/asm.sh bin
# cc65 as an OODOS program (oocc#2) compiling test/oodos's C files and two of the corpus's, against the host's cc65:
# a subset, about 1.5 minutes on 16 CPUs; OOCC_OODOS_CC=all compiles the corpus too
when oodos oodos-cc env OOCC_OODOS_CC=subset sh test/oodos/cc.sh bin
# oodosrun -p (oocc issue 52): a program profiled under OODOS, its split adding up and its report by function the same
# wherever it was loaded
when oodos oodos-prof sh test/oodos/profile.sh bin
# test/corpus/val and test/corpus/ref as OODOS programs (C6(b)): all of them on arm64; on x86-64 a sample, every
# fourth of test/corpus/val's with all of test/corpus/ref and the guards (the owner's answer 3 on C6(b): the whole is
# about 10 minutes on the x86-64 build host's 4 CPUs). The whole runs at the desk, which is arm64 (oocc issue 286).
case $(uname -m) in x86_64 | amd64) OODOS_SAMPLE=4 ;; *) OODOS_SAMPLE=1 ;; esac
when oodos-suites oodos-suites env OOCC_OODOS_SAMPLE=$OODOS_SAMPLE sh test/oodos/suites.sh bin
section "MEDIUM again, optimised: OOCC_OPT=-O (C3(c))" medium native run val ooclib ref misc free irq split muldiv oo2 \
    oo2-lib
when native run env OOCC_MODEL=medium OOCC_OPT=-O sh test/oocc/run.sh "$RUN816" bin
when native val env OOCC_MODEL=medium OOCC_OPT=-O sh test/oocc/val.sh "$RUN816" bin
when native ooclib env OOCC_MODEL=medium OOCC_OPT=-O sh test/oocc/ooclib.sh "$RUN816" bin
when native ref env OOCC_MODEL=medium OOCC_OPT=-O sh test/oocc/ref.sh "$RUN816" bin
when native misc env OOCC_MODEL=medium OOCC_OPT=-O sh test/oocc/misc.sh "$RUN816" bin
when native free env OOCC_MODEL=medium OOCC_OPT=-O sh test/oocc/free/run.sh "$RUN816" bin
when native irq env OOCC_MODEL=medium OOCC_OPT=-O sh test/oocc/irq/run.sh "$RUN816" bin
when native split env OOCC_MODEL=medium OOCC_OPT=-O sh test/oocc/split.sh "$RUN816" bin
when native muldiv env OOCC_MODEL=medium OOCC_OPT=-O sh test/oocc/muldiv/run.sh "$RUN816" bin
when oo2 oo2-lib env OOCC_MODEL=medium OOCC_OPT=-O sh test/oo2/lib.sh bin
section "LARGE: OOCC_MODEL=large (C4(c))" large native run val ooclib ref misc large free irq split muldiv oo2 \
    oo2-lib oo2-s1 diff
when native free env OOCC_MODEL=large sh test/oocc/free/link.sh bin
for o in "" -O; do
    when native run env OOCC_MODEL=large OOCC_OPT="$o" sh test/oocc/run.sh "$RUN816" bin
    when native val env OOCC_MODEL=large OOCC_OPT="$o" sh test/oocc/val.sh "$RUN816" bin
    when native ooclib env OOCC_MODEL=large OOCC_OPT="$o" sh test/oocc/ooclib.sh "$RUN816" bin
    when native ref env OOCC_MODEL=large OOCC_OPT="$o" sh test/oocc/ref.sh "$RUN816" bin
    when native misc env OOCC_MODEL=large OOCC_OPT="$o" sh test/oocc/misc.sh "$RUN816" bin
    # LARGE's own: far pointers, the markers (every mix of models refused), frames (test/oocc/large)
    when native large env OOCC_MODEL=large OOCC_OPT="$o" sh test/oocc/large/run.sh "$RUN816" bin
    when native free env OOCC_MODEL=large OOCC_OPT="$o" sh test/oocc/free/run.sh "$RUN816" bin
    when native irq env OOCC_MODEL=large OOCC_OPT="$o" sh test/oocc/irq/run.sh "$RUN816" bin
    when native split env OOCC_MODEL=large OOCC_OPT="$o" sh test/oocc/split.sh "$RUN816" bin
    when native muldiv env OOCC_MODEL=large OOCC_OPT="$o" sh test/oocc/muldiv/run.sh "$RUN816" bin
    when oo2 oo2-lib env OOCC_MODEL=large OOCC_OPT="$o" sh test/oo2/lib.sh bin
done
# oodos's S1 trial built large (C4(d)): it always compiles with -O, so once
when oo2 oo2-s1 env OOCC_MODEL=large sh test/oo2/s1.sh bin
# 500 seeds past MEDIUM's, about a quarter of its time
when diff diff env OOCC_MODEL=large OOCC_DIFF_SEED=3001 OOCC_DIFF_COUNT=500 sh test/oocc/diff.sh "$RUN816" bin

TIMED=1
step_times
if [ "$MODE" = all ]; then
    echo "=== oocc ci PASSED: $SHA on $(uname -m) ($(date +%T))"
elif [ "$MODE" = steps ]; then
    echo "=== NOT run: the CHANGELOG check, which needs the merge base: \`ci/check.sh changed\` runs it, at a desk"
    echo "=== oocc ci (steps named: ${CHOSEN:-none}) PASSED: $SHA on $(uname -m) ($(date +%T))"
else
    echo "=== oocc ci (changed: ${CHOSEN:-none}) PASSED: $SHA on $(uname -m) ($(date +%T))"
fi
if [ $KEEP -eq 0 ]; then rm -rf "$DIR"; else echo "kept: $DIR"; fi

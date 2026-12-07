#!/bin/sh
# oocc's CI: the committed HEAD, exported to local disk and checked as upstream's Linux CI checks it, plus oocc's
# own checks. Exit 0 only if every step passed.
#
# Usage: ci/check.sh [-j N] [--keep]
#   -j N    parallel jobs (default: the CPU count)
#   --keep  keep the export afterwards (default: removed on success)
#
# It checks what is committed, not the working tree. It exports to local disk because some host mounts lie: on a
# Docker Desktop `fakeowner` mount, `test -x` is true for every file, and upstream's noexec style check then fails
# on every source file.
#
# Steps are upstream's .github/workflows/build-on-pull-request.yml in its order, without `doc` (it needs linuxdoc
# tools) and the mingw cross-build. Then oocc's: the altered-version banner (ci/check-banner.sh), and the 65816 runner
# built (ci/run816.sh) and its self-test (ci/check-run816.sh).

set -e
J=$(nproc 2>/dev/null || echo 2)
KEEP=0
while [ $# -gt 0 ]; do
    case $1 in
        -j) J=$2; shift 2 ;;
        --keep) KEEP=1; shift ;;
        *) echo "usage: $0 [-j N] [--keep]" >&2; exit 2 ;;
    esac
done

ROOT=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
# OOCC_SHA: the commit as ci/remote.sh names it (its remote copy is a new one-commit repository).
SHA=${OOCC_SHA:-$(git -C "$ROOT" rev-parse --short HEAD)}
# Where run816.sh clones ooe-6502 from, and fetch-pin.sh oodos and oofs (C2; C6(a)'s test/oodos too): the export has no origin to derive
# them from, so derive them here, each only if it isn't given.
sib() { git -C "$ROOT" remote get-url origin | sed "s#/oocc\(\.git\)*\$#/$1.git#"; }
[ -n "$OOE6502_URL" ] || OOE6502_URL=$(sib ooe-6502)
[ -n "$OODOS_URL" ] || OODOS_URL=$(sib oodos)
[ -n "$OOFS_URL" ] || OOFS_URL=$(sib oofs)
export OOE6502_URL OODOS_URL OOFS_URL
DIR=$(mktemp -d "${TMPDIR:-/tmp}/oocc-ci-$SHA.XXXXXX")
git -C "$ROOT" archive HEAD | tar -x -C "$DIR"
cd "$DIR"

echo "oocc ci: $SHA on $(uname -m) ($(hostname)), $(cc --version | head -1), -j$J, in $DIR"
step() { echo "=== $* ($(date +%T))"; "$@"; }
# The first run of the native suites is unoptimised whatever the caller has set; the second sets -O. Either way
# they link the library as built above, with -O (libsrc/native816/Makefile): no unoptimised library is built
unset OOCC_OPT
# An export has no .git: give the build the commit, so the banners name it.
B="BUILD_ID=Git $SHA"

step make -j"$J" checkstyle
step make -j"$J" sorted
step make -j"$J" bin USER_CFLAGS=-Werror QUIET=1 "$B"
step make -j"$J" -C src test QUIET=1 "$B"
step make -j"$J" util QUIET=1
step make -j"$J" lib QUIET=1
step make -j"$J" checksp QUIET=1
step make -j"$J" test QUIET=1
step make -C samples platforms QUIET=1
step make -C targettest platforms QUIET=1
step sh ci/check-banner.sh bin
echo "=== the 65816 runner ($(date +%T))"
RUN816=$(sh ci/run816.sh "$DIR/build-run816")
step sh ci/check-run816.sh "$RUN816" bin
step make -C libsrc native816 QUIET=1
step sh test/oocc/run.sh "$RUN816" bin
step sh test/oocc/val.sh "$RUN816" bin
step sh test/oocc/pdclib.sh "$RUN816" bin
step sh test/oocc/ref.sh "$RUN816" bin
step sh test/oocc/misc.sh "$RUN816" bin
step sh test/oocc/large/run.sh "$RUN816" bin
# the freestanding library, for an image with no crt0: its imports, and it under run816, interrupted too
# (plans/oodos-kernel-asks.md)
step sh test/oocc/free/link.sh bin
step sh test/oocc/free/run.sh "$RUN816" bin
# an interrupt handler with its own direct page, interrupting code that keeps values in r4-r7 (plans/r0-loop.md)
step sh test/oocc/irq/run.sh "$RUN816" bin
# a file with more code than a bank, split across banks (plans/code-split.md)
step sh test/oocc/split.sh "$RUN816" bin
# -O against no -O over generated programs: it builds both ways itself, so it isn't run again below
step sh test/oocc/diff.sh "$RUN816" bin
echo "=== the OO-2 under its ROM monitor (C2) ($(date +%T))"
step sh test/oo2/lib.sh bin
step sh test/oo2/s1.sh bin
echo "=== OODOS 2.x's programs, cl65 -t oodos (C6(a), C6(b)) ($(date +%T))"
step sh test/oodos/ld65.sh bin
step sh test/oodos/run.sh bin
# <oodos.h> beside the pinned oodos's os.h (plans/oodos-kernel-asks.md)
step sh test/oodos/osh.sh bin
# test/val and test/ref as OODOS programs (C6(b)): all of them on arm64; on x86-64 a sample, every fourth of
# test/val's with all of test/ref and the guards (the owner's answer 3 on C6(b): the whole is about 10 minutes on
# intel-nuc's 4 CPUs). ci/oodos-suites.sh runs the whole on another machine when wanted.
case $(uname -m) in x86_64 | amd64) OODOS_SAMPLE=4 ;; *) OODOS_SAMPLE=1 ;; esac
step env OOCC_OODOS_SAMPLE=$OODOS_SAMPLE sh test/oodos/suites.sh bin
echo "=== the native suites again, optimised: OOCC_OPT=-O (C3(c)) ($(date +%T))"
step env OOCC_OPT=-O sh test/oocc/run.sh "$RUN816" bin
step env OOCC_OPT=-O sh test/oocc/val.sh "$RUN816" bin
step env OOCC_OPT=-O sh test/oocc/pdclib.sh "$RUN816" bin
step env OOCC_OPT=-O sh test/oocc/ref.sh "$RUN816" bin
step env OOCC_OPT=-O sh test/oocc/misc.sh "$RUN816" bin
step env OOCC_OPT=-O sh test/oocc/large/run.sh "$RUN816" bin
step env OOCC_OPT=-O sh test/oocc/free/run.sh "$RUN816" bin
step env OOCC_OPT=-O sh test/oocc/irq/run.sh "$RUN816" bin
step env OOCC_OPT=-O sh test/oocc/split.sh "$RUN816" bin
step env OOCC_OPT=-O sh test/oo2/lib.sh bin
echo "=== the large data model: OOCC_MODEL=large (C4(c)) ($(date +%T))"
for o in "" -O; do
    step env OOCC_MODEL=large OOCC_OPT="$o" sh test/oocc/run.sh "$RUN816" bin
    step env OOCC_MODEL=large OOCC_OPT="$o" sh test/oocc/val.sh "$RUN816" bin
    step env OOCC_MODEL=large OOCC_OPT="$o" sh test/oocc/pdclib.sh "$RUN816" bin
    step env OOCC_MODEL=large OOCC_OPT="$o" sh test/oocc/ref.sh "$RUN816" bin
    step env OOCC_MODEL=large OOCC_OPT="$o" sh test/oocc/misc.sh "$RUN816" bin
    step env OOCC_MODEL=large OOCC_OPT="$o" sh test/oocc/split.sh "$RUN816" bin
    step env OOCC_MODEL=large OOCC_OPT="$o" sh test/oo2/lib.sh bin
done
# oodos's S1 trial built large (C4(d)): it always compiles with -O, so once
step env OOCC_MODEL=large sh test/oo2/s1.sh bin
# 500 seeds past the small model's, about a quarter of its time
step env OOCC_MODEL=large OOCC_DIFF_SEED=3001 OOCC_DIFF_COUNT=500 sh test/oocc/diff.sh "$RUN816" bin

echo "=== oocc ci PASSED: $SHA on $(uname -m) ($(date +%T))"
if [ $KEEP -eq 0 ]; then rm -rf "$DIR"; else echo "kept: $DIR"; fi

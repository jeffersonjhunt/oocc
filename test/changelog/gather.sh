#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# changelog_gather (oocc#237): tools/changelog.sh, run on a fixed set of fragments (fragments/: 9, 10, 10-more and
# 212, whose names sort otherwise as text, and the README that stays) and a fixed CHANGELOG.md in a scratch folder,
# gives exactly expected.md, and removes the fragments. It guards the release step losing, doubling or misordering an
# entry. Run with the date given, and with it from SOURCE_DATE_EPOCH (946728000, 2000-01-01 12:00 UTC, the fixed time
# this test sets itself, far from any day it runs on). And once with a merge's leftover beside them, 10.md.orig: it
# is refused, and CHANGELOG.md and changelog.d/ are as they were.
#
# Usage: sh test/changelog/gather.sh   (from anywhere)

HERE=$(cd "$(dirname "$0")" && pwd)
TOOL=$HERE/../../tools/changelog.sh
T=$(mktemp -d "${TMPDIR:-/tmp}/oocc-changelog-gather.XXXXXX")
trap 'rm -rf "$T"' EXIT
bad=0
# setup NAME: a scratch tree of the fixed CHANGELOG.md and fragments
setup() {
    w=$T/$1
    mkdir -p "$w/changelog.d"
    cp "$HERE/CHANGELOG.md" "$w/CHANGELOG.md"
    cp "$HERE"/fragments/* "$w/changelog.d/"
}
# one NAME DATE CMD...: gathered, with DATE given (or "" for none), under CMD's environment
one() {
    what=$1 date=$2; shift 2
    setup "$what"
    if ! "$@" sh "$TOOL" -C "$w" 1.2.0 $date >"$w/out" 2>&1; then
        echo "FAIL $what: tools/changelog.sh exited non-zero:"; sed 's/^/  /' "$w/out"; bad=1; return
    fi
    if ! diff -u "$HERE/expected.md" "$w/CHANGELOG.md" >"$w/diff"; then
        echo "FAIL $what: CHANGELOG.md is not expected.md:"; cat "$w/diff"; bad=1; return
    fi
    left=$(cd "$w/changelog.d" && ls -A)
    if [ "$left" != README.md ]; then
        echo "FAIL $what: changelog.d/ should hold README.md alone, holds:" $left; bad=1; return
    fi
    echo "ok   $what"
}
one date-given 2000-01-01 env -u SOURCE_DATE_EPOCH
one source-date-epoch "" env SOURCE_DATE_EPOCH=946728000
# a merge's leftover: refused, nothing changed
setup stray-orig
cp "$HERE/fragments/10.md" "$w/changelog.d/10.md.orig"
cp -R "$w/changelog.d" "$T/stray-before"
if sh "$TOOL" -C "$w" 1.2.0 2000-01-01 >"$w/out" 2>&1; then
    echo "FAIL stray-orig: tools/changelog.sh took changelog.d/10.md.orig:"; sed 's/^/  /' "$w/out"; bad=1
elif ! cmp -s "$HERE/CHANGELOG.md" "$w/CHANGELOG.md" || ! diff -r "$T/stray-before" "$w/changelog.d" >/dev/null; then
    echo "FAIL stray-orig: refused, but CHANGELOG.md or changelog.d/ changed"; bad=1
else
    echo "ok   stray-orig: $(cat "$w/out")"
fi
exit $bad

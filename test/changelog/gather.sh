#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# changelog_gather (oocc#237): tools/changelog.sh, run on a fixed set of fragments (fragments/: 9, 10 and 212, whose
# names sort otherwise as text, and the README that stays) and a fixed CHANGELOG.md in a scratch folder, gives
# exactly expected.md, and removes the fragments. It guards the release step losing, doubling or misordering an
# entry. Run twice: with the date given, and with it from SOURCE_DATE_EPOCH (1798329600, 2026-12-27 UTC), the fixed
# time this test sets itself.
#
# Usage: sh test/changelog/gather.sh   (from anywhere)

HERE=$(cd "$(dirname "$0")" && pwd)
TOOL=$HERE/../../tools/changelog.sh
T=$(mktemp -d "${TMPDIR:-/tmp}/oocc-changelog-gather.XXXXXX")
trap 'rm -rf "$T"' EXIT
bad=0
one() {
    what=$1 date=$2; shift 2
    w=$T/$what
    mkdir -p "$w/changelog.d"
    cp "$HERE/CHANGELOG.md" "$w/CHANGELOG.md"
    cp "$HERE"/fragments/* "$w/changelog.d/"
    if ! "$@" sh "$TOOL" -C "$w" 1.2.0 $date >"$w/out" 2>&1; then
        echo "FAIL $what: tools/changelog.sh exited non-zero:"; sed 's/^/  /' "$w/out"; bad=1; return
    fi
    if ! diff -u "$HERE/expected.md" "$w/CHANGELOG.md" >"$w/diff"; then
        echo "FAIL $what: CHANGELOG.md is not expected.md:"; cat "$w/diff"; bad=1
    fi
    left=$(cd "$w/changelog.d" && ls -A)
    if [ "$left" != README.md ]; then
        echo "FAIL $what: changelog.d/ should hold README.md alone, holds:" $left; bad=1
    fi
    [ "$bad" = 1 ] || echo "ok   $what"
}
one date-given 2026-12-27 env -u SOURCE_DATE_EPOCH
one source-date-epoch "" env SOURCE_DATE_EPOCH=1798329600
exit $bad

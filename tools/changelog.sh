#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# The release's CHANGELOG.md entry from changelog.d/ (oocc#237): every fragment, changelog.d/N.md, under the heading
# "## VERSION (DATE, tag `oocc-VERSION`)", in the order of their issue numbers, put above the newest release's entry;
# then the fragments are removed (changelog.d/README.md stays). The release's summary paragraph, under the heading,
# is written by hand afterwards (doc/release/PROCEDURE.md).
#
# Usage: tools/changelog.sh [-C DIR] VERSION [DATE]
#   VERSION  MAJOR.MINOR.PATCH
#   DATE     YYYY-MM-DD; without it, SOURCE_DATE_EPOCH's day (UTC). Never the clock: with neither, it fails.
#   -C DIR   the tree to work on (default: this script's repository)
#
# It changes nothing, and exits 1, if a file in changelog.d/ other than README.md isn't named N.md, if a fragment is
# empty, if there is none, if CHANGELOG.md still has an Unreleased section, or if it has VERSION's heading already.

set -e
export LC_ALL=C
DIR=$(cd "$(dirname "$0")/.." && pwd)
case ${1:-} in -C) DIR=$2; shift 2 ;; esac
[ $# -ge 1 ] && [ $# -le 2 ] || { echo "usage: $0 [-C DIR] VERSION [DATE]" >&2; exit 2; }
VERSION=$1
fail() { echo "changelog.sh: $*" >&2; exit 1; }
case $VERSION in
    *[!0-9.]* | .* | *. | *..*) fail "not a version: '$VERSION'" ;;
    *.*.*.*) fail "not a version: '$VERSION'" ;;
    *.*.*) ;;
    *) fail "not a version: '$VERSION'" ;;
esac
if [ $# = 2 ]; then
    DATE=$2
elif [ -n "${SOURCE_DATE_EPOCH:-}" ]; then
    case $SOURCE_DATE_EPOCH in *[!0-9]*) fail "SOURCE_DATE_EPOCH is not a number: '$SOURCE_DATE_EPOCH'" ;; esac
    DATE=$(date -u -d "@$SOURCE_DATE_EPOCH" +%Y-%m-%d 2>/dev/null || date -u -r "$SOURCE_DATE_EPOCH" +%Y-%m-%d)
else
    fail "no date: give it, or set SOURCE_DATE_EPOCH (the clock is never read)"
fi
case $DATE in
    [0-9][0-9][0-9][0-9]-[0-1][0-9]-[0-3][0-9]) ;;
    *) fail "not a date (YYYY-MM-DD): '$DATE'" ;;
esac

CL=$DIR/CHANGELOG.md
FD=$DIR/changelog.d
[ -f "$CL" ] || fail "no $CL"
[ -d "$FD" ] || fail "no $FD"
NUMS=
for f in "$FD"/* "$FD"/.[!.]*; do
    [ -e "$f" ] || continue
    n=$(basename "$f")
    [ "$n" != README.md ] || continue
    case ${n%.md} in
        "" | 0* | *[!0-9]*) fail "changelog.d/$n: not a fragment's name (an issue's number, N.md)" ;;
    esac
    [ "$n" != "${n%.md}" ] || fail "changelog.d/$n: not a fragment's name (an issue's number, N.md)"
    grep -q '[^[:space:]]' "$f" || fail "changelog.d/$n is empty"
    NUMS="$NUMS ${n%.md}"
done
[ -n "$NUMS" ] || fail "no fragments in changelog.d/: nothing to release"
! grep -q '^## Unreleased' "$CL" || fail "CHANGELOG.md has an Unreleased section: move its entries into changelog.d/"
! grep -q "^## $VERSION " "$CL" || fail "CHANGELOG.md has $VERSION's heading already"

ORDER=$(for n in $NUMS; do echo "$n"; done | sort -n)
SEC=$CL.section.$$
OUT=$CL.new.$$
trap 'rm -f "$SEC" "$OUT"' EXIT
{
    printf '## %s (%s, tag `oocc-%s`)\n\n' "$VERSION" "$DATE" "$VERSION"
    # each fragment without its leading and trailing blank lines
    for n in $ORDER; do
        awk 'NF { while (b > 0) { print ""; b-- } print; s = 1; next } s { b++ }' "$FD/$n.md"
    done
    echo
} >"$SEC"
# above the first release heading, or at the end if there is none
awk -v sec="$SEC" '
    !done && /^## / { while ((getline l < sec) > 0) print l; done = 1 }
    { print }
    END { if (!done) { if (NR) print ""; while ((getline l < sec) > 0) print l } }
' "$CL" >"$OUT"
mv "$OUT" "$CL"
for n in $ORDER; do rm "$FD/$n.md"; done
echo "changelog.sh: $VERSION ($DATE): $(echo $ORDER | wc -w | tr -d ' ') entries:" $ORDER

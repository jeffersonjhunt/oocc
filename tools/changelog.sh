#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# The release's CHANGELOG.md entry from changelog.d/ (oocc#237): every fragment, changelog.d/N.md or N-WORD.md,
# under the heading "## VERSION (DATE, tag `oocc-VERSION`)", in the order of their issue numbers N, and on one number
# N.md first and then N-WORD.md by WORD, put above the newest release's entry; then the fragments are removed
# (changelog.d/README.md stays). The release's summary paragraph, under the heading, is written by hand afterwards
# (doc/release/PROCEDURE.md).
#
# Usage: tools/changelog.sh [-C DIR] VERSION [DATE]
#   VERSION  MAJOR.MINOR.PATCH
#   DATE     YYYY-MM-DD. A release always gives it. Without it, SOURCE_DATE_EPOCH's day (UTC), for the tests and
#            reproducible runs (the gate tool sets SOURCE_DATE_EPOCH to its fixed test time). Never the clock: with
#            neither, it fails.
#   -C DIR   the tree to work on (default: this script's repository)
#
# It changes nothing, and exits 1, if a file in changelog.d/ other than README.md isn't named N.md or N-WORD.md (N
# a number with no leading 0, WORD letters, digits, '-' and '_'), if a fragment is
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
    FROM=given
elif [ -n "${SOURCE_DATE_EPOCH:-}" ]; then
    case $SOURCE_DATE_EPOCH in *[!0-9]*) fail "SOURCE_DATE_EPOCH is not a number: '$SOURCE_DATE_EPOCH'" ;; esac
    DATE=$(date -u -d "@$SOURCE_DATE_EPOCH" +%Y-%m-%d 2>/dev/null || date -u -r "$SOURCE_DATE_EPOCH" +%Y-%m-%d)
    FROM="from SOURCE_DATE_EPOCH"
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
TAB=$(printf '\t')
KEYS=
for f in "$FD"/* "$FD"/.[!.]*; do
    [ -e "$f" ] || continue
    n=$(basename "$f")
    [ "$n" != README.md ] || continue
    echo "$n" | grep -Eqx '[1-9][0-9]*(-[A-Za-z0-9_-]+)?\.md' ||
        fail "changelog.d/$n: not a fragment's name (N.md or N-WORD.md, N an issue's number)"
    grep -q '[^[:space:]]' "$f" || fail "changelog.d/$n is empty"
    b=${n%.md}
    num=${b%%-*}
    word=${b#"$num"}
    # number, then WORD ('' for N.md, so it comes first), then the name
    KEYS="$KEYS$num$TAB${word#-}$TAB$n
"
done
[ -n "$KEYS" ] || fail "no fragments in changelog.d/: nothing to release"
! grep -q '^## Unreleased' "$CL" || fail "CHANGELOG.md has an Unreleased section: move its entries into changelog.d/"
! grep -q "^## $VERSION " "$CL" || fail "CHANGELOG.md has $VERSION's heading already"

ORDER=$(printf '%s' "$KEYS" | sort -t "$TAB" -k1,1n -k2,2 | cut -f3)
SEC=$CL.section.$$
OUT=$CL.new.$$
trap 'rm -f "$SEC" "$OUT"' EXIT
{
    printf '## %s (%s, tag `oocc-%s`)\n\n' "$VERSION" "$DATE" "$VERSION"
    # each fragment without its leading and trailing blank lines
    for n in $ORDER; do
        awk 'NF { while (b > 0) { print ""; b-- } print; s = 1; next } s { b++ }' "$FD/$n"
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
for n in $ORDER; do rm "$FD/$n"; done
echo "changelog.sh: $VERSION ($DATE, $FROM): $(echo $ORDER | wc -w | tr -d ' ') fragments:" $ORDER

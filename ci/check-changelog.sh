#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# The gate's check that a branch writes no entry into CHANGELOG.md itself (oocc#237): a change's entry is a fragment,
# changelog.d/N.md, so that two open branches never write to the same lines. Without it a branch written the old way
# (an "## Unreleased" section, a bullet in the preamble or under a released version), or one that keeps its line when
# it merges main, brings the conflicts back.
#
# Usage: ci/check-changelog.sh [BASE]   (default origin/main; ci/check.sh changed passes its BASE)
#
# HEAD as committed is compared with the merge base of BASE and HEAD, as ci/check.sh changed chooses its steps. Every
# bullet line (one starting "- " or "* ", after any indent) that `git diff` shows HEAD adding to CHANGELOG.md fails it,
# unless it sits under a version's heading, "## MAJOR.MINOR.PATCH (", that the merge base's CHANGELOG.md hasn't: the
# release's own commit, whose tools/changelog.sh writes that heading and the fragments under it, removing them in the
# same commit. Added prose passes (the owner, on pull request 238), and so do lines a branch only removes or inherited
# from an older main. Its test is test/changelog/check.sh.

ROOT=$(git -C "$(dirname "$0")" rev-parse --show-toplevel) || exit 2
BASE=${1:-origin/main}
MB=$(git -C "$ROOT" merge-base "$BASE" HEAD) || { echo "check-changelog: no merge base of $BASE and HEAD" >&2; exit 2; }
AT=$(git -C "$ROOT" rev-parse --short=9 "$MB")
T=$(mktemp -d "${TMPDIR:-/tmp}/oocc-changelog.XXXXXX")
trap 'rm -rf "$T"' EXIT
git -C "$ROOT" show "$MB:CHANGELOG.md" >"$T/base" 2>/dev/null || : >"$T/base"
git -C "$ROOT" show "HEAD:CHANGELOG.md" >"$T/head" 2>/dev/null || : >"$T/head"
# the version headings the merge base has
grep -E '^## [0-9]+\.[0-9]+\.[0-9]+ \(' "$T/base" >"$T/released" || :
# HEAD's line numbers of the lines the diff adds
git -C "$ROOT" diff -U0 --no-color --no-ext-diff "$MB" HEAD -- CHANGELOG.md |
    awk '/^@@/ { split($3, p, ","); n = substr(p[1], 2); next }
         /^\+\+\+/ { next }
         /^\+/ { print n++ }' >"$T/added"
# each added bullet line of HEAD's, unless under a version heading the merge base hasn't
awk -v added="$T/added" -v released="$T/released" '
    BEGIN {
        while ((getline l < added) > 0) want[l] = 1
        while ((getline l < released) > 0) old[l] = 1
    }
    /^## / { newrel = ($0 ~ /^## [0-9]+\.[0-9]+\.[0-9]+ \(/) && !($0 in old) }
    (FNR in want) && /^[[:space:]]*[-*] / && !newrel { print }
' "$T/head" >"$T/bad"
if [ -s "$T/bad" ]; then
    echo "FAIL: HEAD adds entries to CHANGELOG.md, against $BASE's merge base ($AT), not under a new release's heading:"
    sed 's/^/  /' "$T/bad"
    echo "  Write the entry as changelog.d/N.md, N its issue's number, and take it out of CHANGELOG.md"
    echo "  (changelog.d/README.md)."
    exit 1
fi
echo "ok   no entries added to CHANGELOG.md but under a new release's heading, against $BASE's merge base ($AT)"

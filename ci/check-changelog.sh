#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# The gate's check that a branch adds no lines under "## Unreleased" in CHANGELOG.md (oocc#237): a change's entry is
# a fragment, changelog.d/N.md, so that two open branches never write to the same lines. Without it a branch written
# the old way, or one that keeps its Unreleased line when it merges main, brings the conflicts back.
#
# Usage: ci/check-changelog.sh [BASE]   (default origin/main; ci/check.sh changed passes its BASE)
#
# HEAD as committed is compared with the merge base of BASE and HEAD, as ci/check.sh changed chooses its steps: the
# lines in HEAD's Unreleased section, if it has one, that the merge base's hadn't fail it. A line a branch inherited
# from an older main is not the branch's own and does not.
#
# The release's commit passes with no exception: CHANGELOG.md has no Unreleased section, and tools/changelog.sh puts
# the fragments under the version's own heading ("## 1.15.0 (...)"), removing them in the same commit. It refuses to
# run while an Unreleased section is there.

ROOT=$(git -C "$(dirname "$0")" rev-parse --show-toplevel) || exit 2
BASE=${1:-origin/main}
MB=$(git -C "$ROOT" merge-base "$BASE" HEAD) || { echo "check-changelog: no merge base of $BASE and HEAD" >&2; exit 2; }
# the non-blank lines of REV's Unreleased section: from "## Unreleased" to the next "## " heading
unreleased() {
    git -C "$ROOT" show "$1:CHANGELOG.md" 2>/dev/null |
        awk '/^## / { u = ($0 ~ /^## Unreleased[[:space:]]*$/); next } u && NF'
}
AT=$(git -C "$ROOT" rev-parse --short=9 "$MB")
T=$(mktemp -d "${TMPDIR:-/tmp}/oocc-changelog.XXXXXX")
trap 'rm -rf "$T"' EXIT
unreleased "$MB" >"$T/base"
unreleased HEAD >"$T/head"
if grep -Fxv -f "$T/base" "$T/head" >"$T/added"; then
    echo "FAIL: HEAD adds lines under CHANGELOG.md's Unreleased section, against $BASE's merge base ($AT):"
    sed 's/^/  /' "$T/added"
    echo "  Write the entry as changelog.d/N.md, N its issue's number, and take it out of CHANGELOG.md"
    echo "  (changelog.d/README.md)."
    exit 1
fi
echo "ok   no lines added under CHANGELOG.md's Unreleased section, against $BASE's merge base ($AT)"

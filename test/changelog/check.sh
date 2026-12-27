#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# The CHANGELOG check's test (oocc#237): ci/check-changelog.sh, in a scratch repository of its own holding it and
# the fixed CHANGELOG.md beside this script, on a branch off that base. A sentence added to the intro passes (prose is
# not an entry: the owner, on pull request 238); a bullet added to the intro fails. It guards the check letting an
# entry into CHANGELOG.md, which brings back the conflicts changelog.d/ removed, and its failing the prose around them.
#
# Usage: sh test/changelog/check.sh   (from anywhere: it needs git, not this repository's history)

HERE=$(cd "$(dirname "$0")" && pwd)
T=$(mktemp -d "${TMPDIR:-/tmp}/oocc-changelog-check.XXXXXX")
trap 'rm -rf "$T"' EXIT
export GIT_AUTHOR_NAME=test GIT_AUTHOR_EMAIL=test@example.invalid GIT_COMMITTER_NAME=test
export GIT_COMMITTER_EMAIL=test@example.invalid GIT_CONFIG_NOSYSTEM=1 HOME=$T
# commits at the fixed time 2000-01-01 12:00 UTC, never the clock
export GIT_AUTHOR_DATE="@946728000 +0000" GIT_COMMITTER_DATE="@946728000 +0000"
R=$T/repo
mkdir -p "$R/ci"
cp "$HERE/../../ci/check-changelog.sh" "$R/ci/"
cp "$HERE/CHANGELOG.md" "$R/"
git -C "$R" init -q -b base && git -C "$R" add -A && git -C "$R" commit -q -m base || exit 2
bad=0
# case NAME WANT TEXT: TEXT added after the intro's line, on a branch off base; WANT ok or FAIL
case_() {
    what=$1 want=$2 text=$3
    git -C "$R" checkout -q -B "$what" base
    awk -v t="$text" '{ print } /^The preamble\.$/ { print t }' "$HERE/CHANGELOG.md" >"$R/CHANGELOG.md"
    git -C "$R" commit -q -am "$what"
    if sh "$R/ci/check-changelog.sh" base >"$T/out" 2>&1; then got=ok; else got=FAIL; fi
    if [ "$got" = "$want" ]; then
        echo "ok   $what: $(head -1 "$T/out")"
    else
        echo "FAIL $what: the check said $got, not $want:"; sed 's/^/  /' "$T/out"; bad=1
    fi
}
case_ intro-sentence ok "A sentence of the intro, added."
case_ intro-bullet FAIL "- **New** (oocc#999): an entry written the old way."
exit $bad

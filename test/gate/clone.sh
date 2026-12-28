#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# test/gate/clone.sh: does ci/gate.sh, in a job's kind of clone, choose the steps `ci/check.sh changed` chooses in
# a full clone of the same commit? (oocc issue 256.) A job on the fleet's runner clones one commit into a new
# repository: no remote, no other ref, no history. If ci/gate.sh then compared with the wrong commit, the gate
# would choose other steps than a desk does, fewer among them, and still pass.
#
# In a scratch folder, with nothing fetched from anywhere: a small repository that holds this tree's ci/gate.sh,
# ci/check.sh, ci/test_map.py and ci/test-map.txt and a few paths the map has rules for; a main that went on after
# the branch left it, a branch that merged main once and went on (so the merge base is not where it began), and
# a branch with no commit in common with main. The branch's tip is cloned both ways, the job's way from a
# file:// address given as a job's GITHUB_SERVER_URL and GITHUB_REPOSITORY, and the two `chosen:` lines must be
# the same; the unrelated branch must choose everything.
#
# Usage: sh test/gate/clone.sh        (from anywhere; ci/gate.sh runs it)
set -e
R=$(cd "$(dirname "$0")/../.." && pwd)
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-gate-clone.XXXXXX")
trap 'rm -rf "$W"' EXIT
unset GIT_DIR GIT_WORK_TREE OOCC_SHA
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1 GIT_TERMINAL_PROMPT=0
G="git -c user.name=t -c user.email=t@localhost -c init.defaultBranch=main -c advice.detachedHead=false"
put() { mkdir -p "$(dirname "$1")"; echo "$2" >"$1"; $G add "$1"; $G commit -qm "$1"; }

# the server's repository: <server>/o/oocc.git
mkdir -p "$W/work" "$W/srv/o"
cd "$W/work"
$G init -q .
mkdir ci
cp "$R/ci/gate.sh" "$R/ci/check.sh" "$R/ci/test_map.py" "$R/ci/test-map.txt" ci/
$G add ci
$G commit -qm "the gate's files"
put doc/a.md a
$G checkout -q -b branch
put test/asm/b1.s b1                     # asm
$G checkout -q main
put src/cl65/m1.c m1                     # oodos oodos-suites: main's, merged into the branch below
$G checkout -q branch
$G merge -q --no-edit main
put util/profile/b2.py b2                # profile run816 oodos-prof
$G checkout -q main
put src/cc65/m2.c m2                     # main's alone, after the merge: the branch must not choose it
put libsrc/oo2/m3.s m3
$G checkout -q --orphan other
put doc/o.md o
TIP=$($G rev-parse branch)
OTHER=$($G rev-parse other)
$G clone -q --bare . "$W/srv/o/oocc.git"
$G -C "$W/srv/o/oocc.git" config uploadpack.allowAnySHA1InWant true

# a desk's: a full clone, on the branch, origin its remote
$G clone -q --branch branch "$W/srv/o/oocc.git" "$W/desk"
desk=$(cd "$W/desk" && sh ci/check.sh changed --list 2>"$W/err" | grep '^oocc ci changed: chosen:') ||
    { cat "$W/err"; echo "FAIL: ci/check.sh changed --list in a full clone"; exit 1; }

# a job's: one commit, no remote, no ref (the workflow's checkout step's three commands)
job() {
    rm -rf "$W/job"
    $G init -q "$W/job"
    (cd "$W/job" && $G fetch -q --depth 1 "file://$W/srv/o/oocc.git" "$1" && $G checkout -q --detach FETCH_HEAD &&
        OOCC_GATE_INNER=1 GITHUB_SERVER_URL="file://$W/srv" GITHUB_REPOSITORY=o/oocc sh ci/gate.sh --list 2>&1)
}
out=$(job "$TIP") || { echo "$out"; echo "FAIL: ci/gate.sh --list in a job's clone"; exit 1; }
got=$(echo "$out" | grep '^oocc ci changed: chosen:') || { echo "$out"; echo "FAIL: a job's clone chose nothing"; exit 1; }
[ "$got" = "$desk" ] || {
    echo "FAIL: a job's clone and a full clone choose different steps for one commit:"
    echo "  job:  $got"
    echo "  desk: $desk"
    exit 1
}
case $desk in *" asm oodos-prof profile run816") ;; *) echo "FAIL: the scratch branch chose: $desk"; exit 1 ;; esac
out=$(job "$OTHER") || { echo "$out"; echo "FAIL: ci/gate.sh --list for a commit unrelated to main"; exit 1; }
echo "$out" | grep -q 'everything would be run' ||
    { echo "$out"; echo "FAIL: a commit with nothing in common with main did not choose everything"; exit 1; }
echo "gate clone: a job's clone chooses a full clone's steps (${desk#*chosen: }); an unrelated commit, everything"

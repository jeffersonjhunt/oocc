#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc's gate, as one command for a desk and for a job on the fleet's Actions runner (oocc issue 256;
# .gitea/workflows/gate.yaml runs it; tools/builder/ has the job's image and the runbook): the gate's own two
# checks (test/gate), then `ci/check.sh changed`.
#
# Usage: sh ci/gate.sh [--list] [-j N] [--keep]      (ci/check.sh's options, after its `changed`)
#
# ci/check.sh changed needs the merge base of HEAD and main, and the sibling repositories' addresses, which it
# takes from the remote `origin`. A job's clone has neither: it is one commit (a shallow fetch of the dispatched
# commit into a new repository), with no remote and no other ref. So:
#
#   with a remote `origin` (a desk, a build host's copy that has one): nothing is done here, ci/check.sh fetches
#   origin's main itself and derives the siblings from origin's address.
#
#   with none, in a job: the forge's address is the job's own, GITHUB_SERVER_URL and GITHUB_REPOSITORY, which the
#   runner gives every step (the workflow's checkout clones from the same two). No address is written here. From
#   it, with no login (the repositories are read without one from inside the network; a credential never goes
#   into the gate's command):
#     - main and the WHOLE history of main and of HEAD are fetched (--unshallow): the merge base is then git's own
#       answer, as at a desk, however far main has moved since the branch left it. A depth that is deepened until
#       some common commit shows can give an older common commit than the merge base when the history has merges,
#       so no depth is guessed. The whole history is some tens of megabytes;
#     - the siblings (ooe-6502, oodos, oofs, ooap) are the same owner's repositories on the same server, unless
#       their variables (OOE6502_URL, OODOS_URL, OOFS_URL, OOAP_URL) are already set.
#
# It never runs fewer steps for want of history: a fetch that fails, or no address to fetch from, fails the gate
# (exit 1 or 2: nothing was run); a history with no commit in common with main runs everything (ci/check.sh with
# no mode).
set -e
ROOT=$(git -c safe.directory='*' -C "$(dirname "$0")" rev-parse --show-toplevel)
cd "$ROOT"
g() { git -c safe.directory='*' -C "$ROOT" "$@"; }

# (OOCC_GATE_INNER: test/gate/clone.sh's own runs of this script, in its scratch repositories)
if [ -z "${OOCC_GATE_INNER:-}" ]; then
    echo "=== oocc gate: the gate's own checks ($(date +%T))"
    python3 -I test/gate/test_gate.py
    sh test/gate/clone.sh
fi

if g remote get-url origin >/dev/null 2>&1; then
    exec sh ci/check.sh changed "$@"
fi

[ -n "${GITHUB_SERVER_URL:-}" ] && [ -n "${GITHUB_REPOSITORY:-}" ] || {
    echo "oocc gate: no remote origin here, and no GITHUB_SERVER_URL and GITHUB_REPOSITORY (a job's): there is no" >&2
    echo "  address to fetch main and the sibling repositories from: nothing was run" >&2
    exit 2
}
URL=$GITHUB_SERVER_URL/$GITHUB_REPOSITORY.git
OWNER=${URL%/*}
[ -n "${OOE6502_URL:-}" ] || OOE6502_URL=$OWNER/ooe-6502.git
[ -n "${OODOS_URL:-}" ] || OODOS_URL=$OWNER/oodos.git
[ -n "${OOFS_URL:-}" ] || OOFS_URL=$OWNER/oofs.git
[ -n "${OOAP_URL:-}" ] || OOAP_URL=$OWNER/ooap.git
export OOE6502_URL OODOS_URL OOFS_URL OOAP_URL
export GIT_TERMINAL_PROMPT=0

HEAD=$(g rev-parse HEAD)
DEEP=
[ "$(g rev-parse --is-shallow-repository)" != true ] || DEEP=--unshallow
echo "=== oocc gate: no remote origin (a job's clone): main and the whole history, from the job's own server ($(date +%T))"
# shellcheck disable=SC2086 # DEEP is one option or none
g fetch -q $DEEP "$URL" "+refs/heads/main:refs/remotes/origin/main" "$HEAD" </dev/null || {
    echo "oocc gate: main and the history could not be fetched from the job's server: nothing was run" >&2
    exit 1
}
[ "$(g rev-parse --is-shallow-repository)" != true ] || {
    echo "oocc gate: the clone is still shallow after the fetch: the merge base cannot be trusted: nothing was run" >&2
    exit 1
}
if MB=$(g merge-base origin/main HEAD); then
    echo "oocc gate: main is $(g rev-parse --short=9 origin/main), its merge base with HEAD $(echo "$MB" | cut -c1-9)"
    exec sh ci/check.sh changed origin/main "$@"
fi
case " $* " in *" --list "*)
    echo "oocc gate: HEAD has no commit in common with main: everything would be run (ci/check.sh with no mode)"
    exit 0 ;;
esac
echo "oocc gate: HEAD has no commit in common with main: EVERYTHING is run (ci/check.sh with no mode)"
exec sh ci/check.sh "$@"

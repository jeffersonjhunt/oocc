#!/bin/sh
# Run ci/check.sh on another machine over ssh, for the committed HEAD: a second architecture (x86-64 from an arm64
# primate, or the reverse). The remote needs sh, git, tar, make, cmake and a C/C++ compiler. It is sent oocc's
# export, so it needs no access to oocc's repository; it does clone ooe-6502 (once per pin, ci/run816.sh) from
# OOE6502_URL, so it needs read access to that.
#
# Usage: ci/remote.sh [USER@]HOST [check.sh's options]

set -e
[ $# -ge 1 ] || { echo "usage: $0 [USER@]HOST [-j N] [--keep]" >&2; exit 2; }
HOST=$1; shift
ROOT=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
SHA=$(git -C "$ROOT" rev-parse --short HEAD)

# check.sh exports from a git checkout, so the remote gets a one-commit repository of HEAD's tree.
REMOTE_DIR=oocc-ci/src-$SHA
git -C "$ROOT" archive --format=tar HEAD | ssh "$HOST" "rm -rf ~/$REMOTE_DIR && mkdir -p ~/$REMOTE_DIR && tar -x -C ~/$REMOTE_DIR && cd ~/$REMOTE_DIR && git init -q && git add -A && git -c user.name=oocc-ci -c user.email=ci@localhost commit -qm 'oocc ci: $SHA' && echo exported"
# The remote commit's sha differs from ours: pass ours on, so the banners name the real commit. The remote copy
# has no origin either: pass on where ooe-6502 comes from.
URL=${OOE6502_URL:-$(git -C "$ROOT" remote get-url origin | sed 's#/oocc\(\.git\)*$#/ooe-6502.git#')}
ssh "$HOST" "cd ~/$REMOTE_DIR && OOCC_SHA=$SHA OOE6502_URL='$URL' sh ci/check.sh $*"

#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# test/oodos/suites.sh in full, every test/corpus/val and test/corpus/ref program as an OODOS program (C6(b)), on
# another machine over ssh, for the committed HEAD: what ci/check.sh samples on x86-64 (every fourth of
# test/corpus/val's), run whole when wanted (the owner's answer 3 on C6(b): about 10 minutes on intel-nuc's 4 CPUs).
# As ci/remote.sh does, the remote is sent oocc's export and needs sh, tar, make, cmake, a C/C++ compiler and read
# access to ooe-6502, oodos and oofs (OOE6502_URL, OODOS_URL, OOFS_URL); it builds bin and the native libraries, then
# runs the suites.
#
# Usage: ci/oodos-suites.sh [USER@]HOST
set -e
[ $# -eq 1 ] || { echo "usage: $0 [USER@]HOST" >&2; exit 2; }
HOST=$1
ROOT=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
SHA=$(git -C "$ROOT" rev-parse --short HEAD)
REMOTE_DIR=oocc-ci/oodos-suites-$SHA
sib() { git -C "$ROOT" remote get-url origin | sed "s#/oocc\(\.git\)*\$#/$1.git#"; }
URL=${OOE6502_URL:-$(sib ooe-6502)}
DOS=${OODOS_URL:-$(sib oodos)}
FS=${OOFS_URL:-$(sib oofs)}
git -C "$ROOT" archive --format=tar HEAD |
    ssh "$HOST" "rm -rf ~/$REMOTE_DIR && mkdir -p ~/$REMOTE_DIR && tar -x -C ~/$REMOTE_DIR"
# shellcheck disable=SC2029 # expanded here on purpose
ssh "$HOST" "cd ~/$REMOTE_DIR && export OOE6502_URL='$URL' OODOS_URL='$DOS' OOFS_URL='$FS' &&
    J=\$(nproc 2>/dev/null || echo 2) && echo \"oocc OODOS suites: $SHA on \$(uname -m) (\$(hostname)), -j\$J\" &&
    make -j\$J bin QUIET=1 'BUILD_ID=Git $SHA' >build.log 2>&1 &&
    make -j\$J -C libsrc native816 QUIET=1 >>build.log 2>&1 || { tail -20 build.log; exit 1; }
    s=\$(date +%s); sh test/oodos/suites.sh bin; rc=\$?
    echo \"the suites: \$((\$(date +%s) - s)) s\"
    cd && rm -rf ~/$REMOTE_DIR; exit \$rc"

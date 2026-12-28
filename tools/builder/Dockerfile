# The image this repository's gate runs in on the fleet's Actions runner (the workflow is
# .gitea/workflows/gate.yaml; the runbook is README.md, beside this file). It began as the sdlc skill's
# `forge.py gate init` starter; what follows the starter's list is oocc's, found by running the gate's command
# (`sh ci/check.sh`, every step) in the image on a job's kind of clone, as root.
#
# WHAT OOCC'S GATE NEEDS, and which step needs it:
#   make, gcc, libc6-dev             the tools (`make bin`), ci/style's checks, the native libraries
#   g++, cmake                       ci/run816.sh: ooe-6502's test API and run816, and the OO-2 harnesses that
#                                    test/oo2 and test/oodos build against it
#   curl                             ci/fetch-card.sh: the published OODOS cards, from the assets site, each
#                                    checked against the two SHA-256s its pin holds (gzip is the base's)
#   libsixel-bin                     test/oodos/sixel.sh: /usr/bin/sixel2png, the host's decoder
#   gcc-i686-linux-gnu,              ci/ilp32.sh without Docker (OOCC_ILP32_CC, below): cc65 built where long is
#   libc6-dev-i386-cross             32 bits, linked statically. An x86-64 host runs it as it is
#   qemu-user                        only where the image is not x86-64 (a workstation's arm64 build of this
#                                    file): qemu-i386 runs that cc65 there
# LANG=C.UTF-8 (the base's libc has it; no package): ld65's and cc65's messages quote names with UTF-8 quotation
# marks, and test/oodos/ld65.sh matches one with grep's `.`, which is one byte in the POSIX locale and failed two
# of its checks there. A desk and the fleet's gate tool have a UTF-8 locale.
# git's system-wide safe.directory: a job's clone is root's and the job is root, but a step that steps down or a
# clone made by another user must still be readable.
#
# WHAT A GATE IMAGE MUST CONTAIN, whatever else a project adds (the starter's list):
#   git and CA certificates          the checkout
#   python3                          the mark on the commit (standard library only)
#   sh, coreutils, and util-linux's  the gate step: `flock -w` is the wait in the host's lock's own queue.
#   flock, which has -w              Debian's base image has them. With a flock that has no -w (busybox's) the
#                                    job still runs but waits by tries, which queued gate.sh runs can starve.
# Then add what the gate's command needs (a compiler, an assembler, a test runner, a browser's libraries), in
# the one RUN below, and say here what and why. THIS FILE IS WHERE A PROJECT'S TOOLS GO: nothing is added to the
# fleet's gate tool, its image or a build host for one project's needs. No credential goes into this image or
# its container, and no Docker: the gate job is given no socket.
#
# THE IMAGE'S TAG IS THIS FILE'S SHA-256, all 64 hex digits, and the workflow builds it from this file alone, on
# docker's input, with no build context. So any change here, a comment too, makes a new tag and one build; and
# this file has one FROM, and no COPY, ADD or mount (the gate's test holds that). If it ever must, the tag has to
# cover what comes in.
#
# How far it is pinned:
# - the base, by digest, through the build argument BASE. Its default is the public reference (Debian 13, trixie,
#   the slim variant; the digest is the multi-platform index), so this file builds anywhere as it is and names
#   no registry. The workflow's build gives `--build-arg BASE=<the registry>/ci/<the text after ARG BASE=>`: the
#   registry's own copy of the same manifest, so the digest is the same and docker checks it. It reads that text
#   with sed, so: ONE `ARG BASE=` line, at the start of a line, with no quotes, and one `FROM ${BASE}`. There is
#   no fall-back to Docker Hub: a base that is not in the registry's `ci` fails the build. To move to a new
#   digest, have it copied there first (the runbook says how), then change the line;
# - every Debian package, by the archive's state at one moment: apt reads only snapshot.debian.org at SNAPSHOT, so
#   the same file installs the same versions for as long as that service keeps the moment. No version is written
#   out package by package; the moment fixes them all, the dependencies included;
# - not pinned: the snapshot service being there. Without it a build fails; it never falls back.
# To move to newer packages, change SNAPSHOT (and the base's digest to one from about the same day).

ARG BASE=debian:trixie-slim@sha256:faa19aad47c2bab02ff384beff2e98af8a452d6a089015a639b502e123d48979
FROM ${BASE}

ARG SNAPSHOT=20261226T000000Z
ARG DEBIAN_FRONTEND=noninteractive
# The base has no CA certificates yet, so the archive is read over plain HTTP: apt checks every index against
# Debian's signing keys, which are in the base. A snapshot's indexes are past their Valid-Until by design.
RUN rm -f /etc/apt/sources.list.d/* /etc/apt/sources.list \
    && printf '%s\n' \
        "deb http://snapshot.debian.org/archive/debian/$SNAPSHOT trixie main" \
        "deb http://snapshot.debian.org/archive/debian/$SNAPSHOT trixie-updates main" \
        "deb http://snapshot.debian.org/archive/debian-security/$SNAPSHOT trixie-security main" \
        > /etc/apt/sources.list \
    && apt-get -o Acquire::Check-Valid-Until=false -o Acquire::Retries=3 update \
    && apt-get install -y --no-install-recommends \
        git ca-certificates python3 \
        make gcc g++ libc6-dev cmake curl libsixel-bin \
        gcc-i686-linux-gnu libc6-dev-i386-cross \
    && { [ "$(dpkg --print-architecture)" = amd64 ] \
         || apt-get install -y --no-install-recommends qemu-user; } \
    && rm -rf /var/lib/apt/lists/* \
    && git config --system --add safe.directory '*'

# ci/ilp32.sh builds its 32-bit-long cc65 with this compiler, here, when it is set; without it, in a linux/386
# container, which a gate job cannot start (no Docker in a job).
ENV OOCC_ILP32_CC=i686-linux-gnu-gcc
# the tests' greps read the tools' messages as UTF-8, as at a desk (above)
ENV LANG=C.UTF-8

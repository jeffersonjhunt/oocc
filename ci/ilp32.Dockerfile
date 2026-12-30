# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# ci/ilp32.sh's image (oocc#123, design revision 3's T1): cc65 built by gcc for linux/386, where long is 32 bits as
# CC65.816's host long is on OODOS, with the shift and signed-overflow sanitizers trapping at the first one (musl has
# no sanitizer library to report through: a trap is the report), and every compile ci/ilp32.sh lists run with it.
# The context is a tar of the tree's src, include, test, ci/ilp32.sh and ci/cores.sh, which ci/ilp32.sh sends:
# nothing is mounted.
FROM alpine:3.20
RUN apk add --no-cache build-base
# (the host cc65's BUILD_ID, so that the banners, in every .s, are the same)
ARG BUILD_ID=N/A
COPY src /t/src
RUN make -C /t/src -j"$(nproc)" cc65 "BUILD_ID=$BUILD_ID" QUIET=1 \
        USER_CFLAGS="-fsanitize=shift,signed-integer-overflow -fsanitize-undefined-trap-on-error" >/t/build.log 2>&1 || \
    { cat /t/build.log; exit 1; }
COPY include /t/include
COPY test /t/test
COPY ci/ilp32.sh ci/cores.sh /t/ci/
RUN cd /t && sh ci/ilp32.sh --compile bin/cc65 /out

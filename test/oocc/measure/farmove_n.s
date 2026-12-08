; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc C4(c): the far memcpy measurement, built by farmove.sh: a memcpy that copies nothing, for the call's own
; cost.
        .setcpu "65816"
        .a16
        .i16
        .export _memcpy
        .forceimport __oocc_model_large
        .segment "LIBCODE"
_memcpy:
        rtl

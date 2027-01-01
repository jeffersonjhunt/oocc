; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc#293: -muldiv's start-up check's failure (libsrc/muldiv/mdstart.s) in a freestanding image, which has no
; system layer to say it: an image with no crt0 runs no constructor, so it calls oocc_muldiv_check() itself at its
; start and reports the unit's absence its own way (doc/oodos.md). Should an image of its own run the constructor,
; the CPU stops here. Model-free.

        .setcpu "65816"
        .export __oocc_muldiv_fail

        .segment "LIBCODE"

__oocc_muldiv_fail:
        stp

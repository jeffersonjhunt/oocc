; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; check.py's second module: one selector of a.s's, and one of its own.
        .setcpu "65816"
        .import __sel_count, __sel_alloc
        .segment "CODE"
        .word   __sel_count, __sel_alloc

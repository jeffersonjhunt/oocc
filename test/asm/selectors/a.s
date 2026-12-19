; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; check.py's first module: three selectors, one shared with b.s and one with lib.s; the table's label and count.
        .setcpu "65816"
        .import __sel_initWithX_Cy_C, __sel_count, __sel_set__x_C, __sel_free
        .import __OBJC_SELTAB__, __OBJC_SELCOUNT__, libentry
        .segment "CODE"
        .word   __sel_initWithX_Cy_C, __sel_count, __sel_set__x_C
        .faraddr __OBJC_SELTAB__
        .byte   0
        .word   __OBJC_SELCOUNT__
        .faraddr libentry
        .byte   0

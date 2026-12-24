; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc 2.0, step B (oocc#184): the selector table ld65 writes (its SELECTORS feature, doc/design/objc-message-send.md
; section 2), for selname.c and selreg.c: at each selector's own offset (8, 16, ...), a 4-byte far pointer to its
; name, the names sorted. Model-free: the table is reached by long addressing only.

        .setcpu "65816"
        .a16
        .i16
        .export __objc_seltab
        .import __OBJC_SELTAB__

        .segment "LIBCODE"

; const char __far * const __far *_objc_seltab (void): the table's far address, in A and X
__objc_seltab:
        lda     #.loword(__OBJC_SELTAB__)
        ldx     #^__OBJC_SELTAB__
        rtl

; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc 2.0's groundwork (oocc#117): const char __far *sel_getName (SEL sel), the selector's name from the table
; ld65 writes (its SELECTORS feature, doc/design/objc-message-send.md section 2): at the selector's own offset, a
; 4-byte far pointer to the name. Model-free: the result is far in every model.

        .setcpu "65816"
        .a16
        .i16
        .export _sel_getName
        .import __OBJC_SELTAB__

r0      = $00

        .segment "LIBCODE"

_sel_getName:
        clc
        adc     #.loword(__OBJC_SELTAB__)       ; the table is within one bank
        sta     r0
        lda     #^__OBJC_SELTAB__
        sta     r0+2
        ldy     #2
        lda     [r0],y                          ; the name's bank
        tax
        lda     [r0]                            ; its low word
        rtl

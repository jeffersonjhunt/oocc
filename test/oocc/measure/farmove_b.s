; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc C4(c): the far memcpy measurement, built by farmove.sh: answer 4 (b), a word loop by [r0],y and [r1],y,
; no MVN.
        .setcpu "65816"
        .a16
        .i16
        .export _memcpy
        .forceimport __oocc_model_large
r0      = $00
r1      = $04
        .segment "LIBCODE"
_memcpy:
        sta     r0
        stx     r0+2
        lda     4,s
        sta     r1
        lda     6,s
        sta     r1+2
        ldy     #0
        lda     8,s
        lsr     a
        beq     odd
        tax
loop:   lda     [r1],y
        sta     [r0],y
        iny
        iny
        dex
        bne     loop
odd:    lda     8,s
        lsr     a
        bcc     done
        sep     #$20
        .a8
        lda     [r1],y
        sta     [r0],y
        rep     #$20
        .a16
done:   lda     r0
        ldx     r0+2
        rtl

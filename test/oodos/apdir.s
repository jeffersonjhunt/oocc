; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc#294: the direct path by hand, as doc/oodos.md's "The OO-AP's direct mode" gives it for a program to copy, in
; three pieces so APDIR.816 (apdir.c) can stop between DIN's writes: DWPTR, DIN's words, then DOP and BUSY's wait.
; The card's registers' address is apdir.c's ap_regs (ooap_direct's); a 16-bit store to the card is its two bytes,
; the lower first. Called from C (spec/abi-65816.md): the first argument in A, the second at 4,s; r0-r1 scratch.

        .setcpu "65816"
        .a16
        .i16

        .export _ap_start, _ap_din, _ap_dop
        .import _ap_regs, _ap_vin, _ap_words, _ap_op
        .forceimport __oocc_model_large ; the large data model's: DBR is the data bank, where the variables are

OOAP = 0                                ; the registers' offsets in the card's block
        .include "ooap/ooap.inc"

r0      = $00                           ; the card's registers, 24 bits
r1      = $04                           ; a count

        .segment "CODE"

; r0 = the card's registers
regs:   lda     a:_ap_regs
        sta     r0
        lda     a:_ap_regs + 2
        sta     r0 + 2
        rts

; void ap_start (void): DWPTR = ap_vin's byte 0
_ap_start:
        jsr     regs
        lda     a:_ap_vin
        and     #$00FF
        xba                             ; the byte (low) 0, the register (high)
        ldy     #OOAP_DWPTR
        sta     [r0],y                  ; one 16-bit store: both bytes
        rtl

; void ap_din (unsigned first, unsigned n): ap_words[first] to [first + n - 1] through DIN
_ap_din:
        asl     a
        tax                             ; X: the first word's byte in ap_words
        jsr     regs
        lda     4,s
        beq     @end
        sta     r1
        ldy     #OOAP_DIN
@word:  lda     a:_ap_words,x
        sta     [r0],y                  ; DIN: the next two bytes, one 16-bit store
        inx
        inx
        dec     r1
        bne     @word
@end:   rtl

; unsigned ap_dop (void): DOP = ap_op's 4 bytes, +3 last, which issues it; DSTAT until BUSY clears: DERR
_ap_dop:
        jsr     regs
        lda     a:_ap_op                ; +0 the operation, +1 the lanes
        ldy     #OOAP_DOP
        sta     [r0],y
        lda     a:_ap_op + 2            ; +2 the registers, +3 the second source: the high byte, written last
        ldy     #OOAP_DOP + 2
        sta     [r0],y
        sep     #$20
        .a8
        ldy     #OOAP_DSTAT
@busy:  lda     [r0],y
        bmi     @busy
        ldy     #OOAP_DERR
        lda     [r0],y
        rep     #$20
        .a16
        and     #$00FF
        rtl

; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc#123: llrq.c's callees, written to spec/abi-65816.md sections 3 to 5 by hand. Each fills the scratch
; direct page, r0 to r3 and rq ($00-$0F, $22-$29), with a pattern before it returns, so that a caller that kept
; anything there across the call gets the pattern back. The same code serves both models: a long long result's
; hidden address is the caller's temporary, on the stack in bank 0, so X (its bank in LARGE) is returned as 0.

        .setcpu "65816"
        .a16
        .i16
        .export _clobi, _clobll

rq      = $22

        .segment "CODE"

; int clobi (void): 3
_clobi: jsr     fill
        lda     #3
        rtl

; long long clobll (void): 0x0000000100000002, by the hidden address in A
_clobll:
        sta     $00                     ; the address, in bank 0, through [r0]
        stz     $02
        ldy     #0
        lda     #2
        sta     [$00],y
        ldy     #4
        lda     #1
        sta     [$00],y
        lda     #0
        ldy     #2
        sta     [$00],y
        ldy     #6
        sta     [$00],y
        lda     $00
        pha
        jsr     fill
        pla
        ldx     #0
        rtl

fill:   lda     #$A55A
        sta     $00
        sta     $02
        sta     $04
        sta     $06
        sta     $08
        sta     $0A
        sta     $0C
        sta     $0E
        sta     rq
        sta     rq+2
        sta     rq+4
        sta     rq+6
        rts

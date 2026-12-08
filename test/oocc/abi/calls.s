; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc C1(a): the calling convention's call sequences (spec/abi-65816.md sections 3, 6 and 7), run in run816 with
; D = $1234: a direct call with the first argument in A, and __callr0 to another bank and to offset $0000 of a
; bank with a 32-bit first argument in A and X. Exit 42 if D, S and every result are right, 1 if not; without
; __callr0's DEC A it exits 1. Build: ca65 --cpu 65816 calls.s; ld65 -C calls.cfg. C1(a)'s tests will run it.

        .p816
        .smart -
        .a16
        .i16
r0      = $00
        .segment "CODE"
entry:  tsc
        sta     $E000           ; S on entry
        phd
        lda     #$1234          ; D not 0, not page-aligned
        tcd
        pea     40              ; direct: add(2, 40)
        lda     #2
        jsl     f:_add
        ply
        cmp     #42
        bne     bad
        pea     40              ; through r0: add2(2, 40), in bank 2
        lda     #.loword(_add2)
        sta     r0
        lda     #^_add2
        sta     r0+2
        lda     #2
        jsl     f:__callr0
        ply
        cmp     #42
        bne     bad
        pea     7               ; through r0, target at $030000: at0(0x00100003L, 7): A + X + 7 = 3 + $10 + 7
        lda     #.loword(_at0)
        sta     r0
        lda     #^_at0
        sta     r0+2
        lda     #3
        ldx     #$10
        jsl     f:__callr0
        ply
        cmp     #$1A
        bne     bad
        tdc
        cmp     #$1234
        bne     bad
        pld
        tsc
        cmp     $E000
        bne     bad2
        lda     #42
        rtl
bad:    pld
bad2:   lda     #1
        rtl
__callr0:
        tay
        sep     #$20
        lda     r0+2
        pha
        rep     #$20
        lda     r0
        dec     a
        pha
        tya
        rtl
        .segment "FAR": far
_add:   clc
        adc     4,s
        rtl
_add2:  clc
        adc     4,s
        rtl
        .segment "AT0": far
_at0:   stx     r0              ; A + X + the stacked argument
        clc
        adc     r0
        clc
        adc     4,s
        rtl

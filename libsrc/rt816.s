; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc C1(b)-(d): the native 65816 runtime: __callr0 (spec/abi-65816.md section 7), and the 16- and 32-bit
; multiply, divide and modulo (spec/abi-65816.md),
; called by JSL from the code cc65 --native816 generates: the left operand in A (A/X for 32 bits: low word, high
; word), the right in r0 (r0 and r0+2), the result in A (A/X). They use r0 to r2 (scratch at a call) and keep D,
; DBR, S and r3 (the code generator's hold register). Division by 0 gives a quotient of $FFFF and the dividend as
; the remainder; C leaves it undefined. This lives here, beside crt0, until C1(e) builds the library.

        .setcpu "65816"
        .a16
        .i16
        .export n816_mul16, n816_udiv16, n816_umod16, n816_sdiv16, n816_smod16
        .export n816_mul32, n816_udiv32, n816_umod32, n816_sdiv32, n816_smod32
        .export __callr0

r0      = $00
r1      = $04
r2      = $08

        .segment "LIBCODE"     ; the library's code: bank 2 (run816.cfg)

; A = A * r0 (the low 16 bits, the same signed or not)
n816_mul16:
        sta     r2
        lda     r0
        sta     r2+2
        lda     #$0000
@loop:  ldx     r2+2
        beq     @done
        lsr     r2+2
        bcc     @skip
        clc
        adc     r2
@skip:  asl     r2
        bra     @loop
@done:  rtl

; r2 = A / r0, r1 = A % r0, unsigned
udiv:   sta     r2
        stz     r1
        ldx     #16
@loop:  asl     r2
        rol     r1
        lda     r1
        sec
        sbc     r0
        bcc     @next
        sta     r1
        inc     r2
@next:  dex
        bne     @loop
        rts

; Make A and r0 positive; r2+2 bit 0: negate the quotient, bit 1: negate the remainder
sprep:  stz     r2+2
        cmp     #$8000
        bcc     @a
        eor     #$FFFF
        inc     a
        ldx     #$0003
        stx     r2+2
@a:     tay
        lda     r0
        bpl     @b
        eor     #$FFFF
        inc     a
        sta     r0
        lda     r2+2
        eor     #$0001
        sta     r2+2
@b:     tya
        rts

n816_udiv16:
        jsr     udiv
        lda     r2
        rtl

n816_umod16:
        jsr     udiv
        lda     r1
        rtl

n816_sdiv16:
        jsr     sprep
        jsr     udiv
        lda     r2+2
        and     #$0001
        beq     @pos
        lda     r2
        eor     #$FFFF
        inc     a
        rtl
@pos:   lda     r2
        rtl

n816_smod16:
        jsr     sprep
        jsr     udiv
        lda     r2+2
        and     #$0002
        beq     @pos
        lda     r1
        eor     #$FFFF
        inc     a
        rtl
@pos:   lda     r1
        rtl
;
; 32 bits
;

; A/X = A/X * r0 (the low 32 bits); r2 the multiplicand, r1 the product
n816_mul32:
        sta     r2
        stx     r2+2
        stz     r1
        stz     r1+2
@loop:  lda     r0
        ora     r0+2
        beq     @done
        lsr     r0+2
        ror     r0
        bcc     @skip
        clc
        lda     r1
        adc     r2
        sta     r1
        lda     r1+2
        adc     r2+2
        sta     r1+2
@skip:  asl     r2
        rol     r2+2
        bra     @loop
@done:  lda     r1
        ldx     r1+2
        rtl

; r2 = r2 / r0, r1 = r2 % r0, unsigned
udiv32: stz     r1
        stz     r1+2
        ldy     #32
@loop:  asl     r2
        rol     r2+2
        rol     r1
        rol     r1+2
        lda     r1
        sec
        sbc     r0
        tax
        lda     r1+2
        sbc     r0+2
        bcc     @next
        sta     r1+2
        stx     r1
        inc     r2                      ; bit 0 is clear after the ASL
@next:  dey
        bne     @loop
        rts

; r2 = |A/X|, r0 = |r0|; Y bit 0: negate the quotient, bit 1: negate the remainder
sprep32:
        sta     r2
        stx     r2+2
        ldy     #$0000
        cpx     #$8000
        bcc     @a
        lda     r2
        eor     #$FFFF
        clc
        adc     #$0001
        sta     r2
        lda     r2+2
        eor     #$FFFF
        adc     #$0000
        sta     r2+2
        ldy     #$0003
@a:     lda     r0+2
        bpl     @b
        lda     r0
        eor     #$FFFF
        clc
        adc     #$0001
        sta     r0
        lda     r0+2
        eor     #$FFFF
        adc     #$0000
        sta     r0+2
        tya
        eor     #$0001
        tay
@b:     rts

; A/X = -reg (a long on the direct page)
.macro  NEGTO   reg
        lda     reg
        eor     #$FFFF
        clc
        adc     #$0001
        tay
        lda     reg+2
        eor     #$FFFF
        adc     #$0000
        tax
        tya
.endmacro

n816_udiv32:
        sta     r2
        stx     r2+2
        jsr     udiv32
        lda     r2
        ldx     r2+2
        rtl

n816_umod32:
        sta     r2
        stx     r2+2
        jsr     udiv32
        lda     r1
        ldx     r1+2
        rtl

n816_sdiv32:
        jsr     sprep32
        phy
        jsr     udiv32
        pla
        and     #$0001
        beq     @pos
        NEGTO   r2
        rtl
@pos:   lda     r2
        ldx     r2+2
        rtl

n816_smod32:
        jsr     sprep32
        phy
        jsr     udiv32
        pla
        and     #$0002
        beq     @pos
        NEGTO   r1
        rtl
@pos:   lda     r1
        ldx     r1+2
        rtl
;
; Calls through a pointer (C1(d))
;

; Call the function whose address is in r0 (low 16) and r0+2 (bank), with the stacked arguments pushed and the
; first argument in A (and X): spec/abi-65816.md section 7. A and X reach the target unchanged; Y is clobbered.
; Reads r0 through D, so it serves any D.
__callr0:
        tay                     ; keep A
        sep     #$20
        lda     r0+2            ; the bank, through D
        pha
        rep     #$20
        lda     r0
        dec     a               ; RTL adds 1 to the address it pulls
        pha                     ; the address - 1
        tya
        rtl                     ; into the target, which returns to __callr0's caller

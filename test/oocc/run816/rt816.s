; oocc C1(b): the native 65816 runtime's 16-bit multiply, divide and modulo (spec/abi-65816.md), called by JSL
; from the code cc65 --native816 generates: the left operand in A, the right in r0, the result in A. They use
; r0 to r2 (scratch at a call) and keep D, DBR and S. Division by 0 gives a quotient of $FFFF and the dividend as
; the remainder; C leaves it undefined. This lives here, beside crt0, until C1(e) builds the library.

        .setcpu "65816"
        .a16
        .i16
        .export n816_mul16, n816_udiv16, n816_umod16, n816_sdiv16, n816_smod16

r0      = $00
r1      = $04
r2      = $08

        .code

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

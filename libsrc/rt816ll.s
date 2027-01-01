; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc#123: the native 65816 runtime's 64-bit (long long) helpers, a module of their own beside rt816.s, so that
; only a program that calls one links them. Called by JSL from the code cc65 generates: the value in rq, the
; long long primary ($22-$29 of the direct page, spec/abi-65816.md section 5), its low word first; the result in
; rq. They keep D, DBR, S and r4 to r7, and use A, X and Y.
; - The shifts: the value in rq, the count in A (taken modulo 64: C leaves a count of 64 or more undefined). They
;   read none of r0 to r3 and keep them.
; - Multiply, divide and remainder (stage 2): the left operand in r0 and r1 (r0 its low half), the right in rq.
;   They change r0 to r3. A divisor of 0 gives a quotient of all ones and the dividend as the remainder, as
;   rt816.s's 16- and 32-bit helpers do (C leaves it undefined); signed, both are the unsigned ones of the
;   operands' magnitudes, their signs then fixed as for any other divisor.

        .setcpu "65816"
        .a16
        .i16
; oocc#293: assembled with OOCC_MULDIV defined, lib/muldiv.lib's module (rt816.s has the why): the multiply and the
; unsigned divide on the NorthBridge's unit, at 64 bits, with interrupts off from the first store to the last load;
; the shifts and the signs as here. It exports __oocc_muldiv_ll, which rt816.s's unit module forces in.

        .export n816_shl64, n816_shr64, n816_sar64
        .export n816_mul64, n816_udiv64, n816_umod64, n816_sdiv64, n816_smod64
.ifdef OOCC_MULDIV
        .export __oocc_muldiv_ll : absolute = 1
.endif

r0      = $00
r1      = $04
r2      = $08
r3      = $0C
rq      = $22

        .segment "LIBCODE"     ; the library's code: bank 2 (run816.cfg)

; rq = rq << A
n816_shl64:
        and     #$003F
        tay
@word:  cpy     #16
        bcc     @bits
        lda     rq+4                    ; a word at a time while 16 or more
        sta     rq+6
        lda     rq+2
        sta     rq+4
        lda     rq
        sta     rq+2
        stz     rq
        tya
        sbc     #16                     ; C is set: cpy found Y >= 16
        tay
        bra     @word
@bits:  cpy     #0
        beq     @done
@bit:   asl     rq
        rol     rq+2
        rol     rq+4
        rol     rq+6
        dey
        bne     @bit
@done:  rtl

; rq = rq >> A, unsigned
n816_shr64:
        ldx     #0                      ; what comes in at the top: 0
        bra     shr

; rq = rq >> A, signed: the sign comes in at the top
n816_sar64:
        tay
        lda     rq+6
        asl     a                       ; C = the sign
        lda     #0
        adc     #$FFFF
        eor     #$FFFF                  ; $FFFF if negative, else 0
        tax
        tya

; rq = rq >> A, X the word that comes in at the top ($FFFF or 0)
shr:    and     #$003F
        tay
@word:  cpy     #16
        bcc     @bits
        lda     rq+2
        sta     rq
        lda     rq+4
        sta     rq+2
        lda     rq+6
        sta     rq+4
        stx     rq+6
        tya
        sbc     #16                     ; C is set: cpy found Y >= 16
        tay
        bra     @word
@bits:  cpy     #0
        beq     @done
@bit:   txa
        asl     a                       ; C = the bit that comes in: the sign, or 0
        ror     rq+6
        ror     rq+4
        ror     rq+2
        ror     rq
        dey
        bne     @bit
@done:  rtl

.ifdef OOCC_MULDIV
        .include "muldiv/md.inc"

; The unit's A = r0:r1 (its low 64 bits; a divide's high 64 are 0), B = rq: B's high byte, last, starts it. MDCTL
; first, with interrupts off (the caller's PHP and SEI)
.macro  MDOPS   ctl
        lda     #ctl
        sta     f:NB_MDCTL
        lda     r0
        sta     f:NB_MDA
        lda     r0+2
        sta     f:NB_MDA+2
        lda     r1
        sta     f:NB_MDA+4
        lda     r1+2
        sta     f:NB_MDA+6
.if ctl & NB_MD_DIV
        lda     #$0000
        sta     f:NB_MDA+8
        sta     f:NB_MDA+10
        sta     f:NB_MDA+12
        sta     f:NB_MDA+14
.endif
        lda     rq
        sta     f:NB_MDB
        lda     rq+2
        sta     f:NB_MDB+2
        lda     rq+4
        sta     f:NB_MDB+4
        lda     rq+6
        sta     f:NB_MDB+6
.endmacro

; rq = r0:r1 * rq, the low 64 bits, signed and unsigned alike
n816_mul64:
        php
        sei
        MDOPS   NB_MD_W64 | NB_MD_MUL
        lda     f:NB_MDP
        sta     rq
        lda     f:NB_MDP+2
        sta     rq+2
        lda     f:NB_MDP+4
        sta     rq+4
        lda     f:NB_MDP+6
        sta     rq+6
        plp
        rtl

; r0:r1 = r0:r1 / rq, r2:r3 = r0:r1 % rq, unsigned. A divisor of 0: the quotient all ones and the dividend the
; remainder, the unit's answer (its dividend's high half is 0), as the loop's below
udiv:   php
        sei
        MDOPS   NB_MD_W64 | NB_MD_DIV
        lda     f:NB_MDQ
        sta     r0
        lda     f:NB_MDQ+2
        sta     r0+2
        lda     f:NB_MDQ+4
        sta     r1
        lda     f:NB_MDQ+6
        sta     r1+2
        lda     f:NB_MDREM
        sta     r2
        lda     f:NB_MDREM+2
        sta     r2+2
        lda     f:NB_MDREM+4
        sta     r3
        lda     f:NB_MDREM+6
        sta     r3+2
        plp
        rts
.else
; rq = r0:r1 * rq, the low 64 bits, signed and unsigned alike: shift and add. The multiplier, rq, is shifted
; right a bit a pass until it is 0, so a small one takes few passes; the multiplicand, r0:r1, left; the product
; is built in r2:r3.
n816_mul64:
        stz     r2
        stz     r2+2
        stz     r3
        stz     r3+2
@loop:  lda     rq
        ora     rq+2
        ora     rq+4
        ora     rq+6
        beq     @done
        lsr     rq+6
        ror     rq+4
        ror     rq+2
        ror     rq
        bcc     @skip
        clc
        lda     r2
        adc     r0
        sta     r2
        lda     r2+2
        adc     r0+2
        sta     r2+2
        lda     r3
        adc     r1
        sta     r3
        lda     r3+2
        adc     r1+2
        sta     r3+2
@skip:  asl     r0
        rol     r0+2
        rol     r1
        rol     r1+2
        bra     @loop
@done:  ldx     #r2
        brl     toq

; r0:r1 = r0:r1 / rq, r2:r3 = r0:r1 % rq, unsigned: a pass a bit, the dividend shifted into the remainder and
; the quotient's bits into the dividend's bottom. Whole words of 0 at the dividend's top are skipped first, a
; word a time, so a small dividend takes few passes. The remainder's 65th bit, which a divisor over 2^63 can
; give, is the carry out of the shift: with it set the remainder is over the divisor.
udiv:   lda     rq                      ; a divisor of 0 (code review CR-2): the quotient all ones, the
        ora     rq+2                    ; remainder the dividend, whatever the dividend's size (the loop
        ora     rq+4                    ; after the skip would give ones only for the words it passed)
        ora     rq+6
        bne     @go
        lda     r0
        sta     r2
        lda     r0+2
        sta     r2+2
        lda     r1
        sta     r3
        lda     r1+2
        sta     r3+2
        lda     #$FFFF
        sta     r0
        sta     r0+2
        sta     r1
        sta     r1+2
        rts
@go:    stz     r2
        stz     r2+2
        stz     r3
        stz     r3+2
        ldy     #64
@skip:  lda     r1+2
        bne     @loop
        cpy     #16
        beq     @loop                   ; the last word: its bits are passed one at a time
        lda     r1
        sta     r1+2
        lda     r0+2
        sta     r1
        lda     r0
        sta     r0+2
        stz     r0
        tya
        sec
        sbc     #16
        tay
        bra     @skip
@loop:  asl     r0
        rol     r0+2
        rol     r1
        rol     r1+2
        rol     r2
        rol     r2+2
        rol     r3
        rol     r3+2
        bcs     @sub                    ; the 65th bit
        lda     r3+2
        cmp     rq+6
        bne     @cmp
        lda     r3
        cmp     rq+4
        bne     @cmp
        lda     r2+2
        cmp     rq+2
        bne     @cmp
        lda     r2
        cmp     rq
@cmp:   bcc     @next                   ; the remainder below the divisor
@sub:   sec
        lda     r2
        sbc     rq
        sta     r2
        lda     r2+2
        sbc     rq+2
        sta     r2+2
        lda     r3
        sbc     rq+4
        sta     r3
        lda     r3+2
        sbc     rq+6
        sta     r3+2
        inc     r0                      ; the quotient's bit: bit 0 is 0 after the shift
@next:  dey
        bne     @loop
        rts

.endif

; The 8 bytes at X on the direct page = their negation
negx:   sec
        lda     #$0000
        sbc     0,x
        sta     0,x
        lda     #$0000
        sbc     2,x
        sta     2,x
        lda     #$0000
        sbc     4,x
        sta     4,x
        lda     #$0000
        sbc     6,x
        sta     6,x
        rts

; r0:r1 and rq made positive, for the signed divide and remainder
sabs:   lda     r1+2
        bpl     @q
        ldx     #r0
        jsr     negx
@q:     lda     rq+6
        bpl     @done
        ldx     #rq
        jsr     negx
@done:  rts

; rq = the 8 bytes at X on the direct page
toq:    lda     0,x
        sta     rq
        lda     2,x
        sta     rq+2
        lda     4,x
        sta     rq+4
        lda     6,x
        sta     rq+6
        rtl

n816_udiv64:
        jsr     udiv
        ldx     #r0
        bra     toq

n816_umod64:
        jsr     udiv
        ldx     #r2
        bra     toq

; C's division: toward 0, the quotient negative if the operands' signs differ
n816_sdiv64:
        lda     r1+2
        eor     rq+6
        pha                             ; bit 15: the quotient's sign
        jsr     sabs
        jsr     udiv
        ldx     #r0
        bra     sfix

; The remainder takes the dividend's sign
n816_smod64:
        lda     r1+2
        pha                             ; bit 15: the remainder's sign
        jsr     sabs
        jsr     udiv
        ldx     #r2
sfix:   pla
        bpl     @pos
        jsr     negx
@pos:   bra     toq

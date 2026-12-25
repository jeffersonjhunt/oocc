; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc#123: the native 65816 runtime's 64-bit (long long) helpers, a module of their own beside rt816.s, so that
; only a program that calls one links them. Called by JSL from the code cc65 generates: the value in rq, the
; long long primary ($22-$29 of the direct page, spec/abi-65816.md section 5), its low word first; a shift's
; count in A (taken modulo 64: C leaves a count of 64 or more undefined); the result in rq. They use A, X and Y,
; read none of r0 to r3, and keep D, DBR, S and r0 to r7.

        .setcpu "65816"
        .a16
        .i16
        .export n816_shl64, n816_shr64, n816_sar64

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

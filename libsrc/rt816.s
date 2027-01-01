; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc C1(b)-(d): the native 65816 runtime: __callr0 (spec/abi-65816.md section 7), and the 16- and 32-bit
; multiply, divide and modulo (spec/abi-65816.md),
; called by JSL from the code cc65 generates: the left operand in A (A/X for 32 bits: low word, high
; word), the right in r0 (r0 and r0+2), the result in A (A/X). They use r0 to r2 (scratch at a call) and keep D,
; DBR, S and r3 (the code generator's hold register). Division by 0 gives a quotient of $FFFF and the dividend as
; the remainder; C leaves it undefined. This lives here, beside crt0, until C1(e) builds the library.

;
; oocc#293: assembled with OOCC_MULDIV defined, lib/muldiv.lib's module, the same helpers on the NorthBridge's
; multiply and divide unit (oo-2's hw/design.md, "Revision 7: the multiplier and divider"), for what still calls a
; helper in a program built with -muldiv (the library's own code, assembly): the same registers in and out, the same
; scratch, the same results bit for bit (the signs kept here, as below; a divisor of 0 is the unit's own answer,
; the dividend's high half being 0). Each operation's stores and loads run with interrupts off on this CPU (PHP,
; SEI ... PLP), so nothing saves the unit. It exports __oocc_muldiv, which every -muldiv module imports, and forces
; in the 64-bit helpers' unit versions (rt816ll.s's, __oocc_muldiv_ll) and the start-up check (mdstart.s's
; constructor, __oomuldiv); and oocc_muldiv_check(), the check itself, which a freestanding image calls.

        .setcpu "65816"
        .a16
        .i16
        .export n816_mul16, n816_udiv16, n816_umod16, n816_sdiv16, n816_smod16
        .export n816_mul32, n816_udiv32, n816_umod32, n816_sdiv32, n816_smod32
        .export __callr0
.ifdef OOCC_MULDIV
        .export __oocc_muldiv : absolute = 1
        .export _oocc_muldiv_check
        .forceimport __oocc_muldiv_ll, __oomuldiv
.endif

r0      = $00
r1      = $04
r2      = $08

        .segment "LIBCODE"     ; the library's code: bank 2 (run816.cfg)

.ifdef OOCC_MULDIV
        .include "muldiv/md.inc"

; int oocc_muldiv_check(void): 0 if the chipset has the unit, NB_ID $D7 to $DF (revision 7 or later), else 1. A
; bridge before revision 7 reads $D5 or $D6, and a machine with none (run816 without --chipset) reads no $Dx.
_oocc_muldiv_check:
        sep     #$20
        lda     f:NB_ID
        rep     #$20
        and     #$00FF
        cmp     #$00D7
        bcc     @no
        cmp     #$00E0
        bcs     @no
        lda     #$0000
        rtl
@no:    lda     #$0001
        rtl

; 16 bits: A op r0. MD16 OP: the unsigned operation on A (the dividend or multiplicand) and r0; its result in A
.macro  MD16    op
        php
        sei
        sta     f:NB_MDA
.if op <> MD_MUL
        lda     #$0000                  ; the dividend's high half
        sta     f:NB_MDA+2
        lda     #NB_MD_W16 | NB_MD_DIV
.else
        lda     #NB_MD_W16 | NB_MD_MUL
.endif
        sta     f:NB_MDCTL
        lda     r0
        sta     f:NB_MDB                ; $110, then $111: it starts
.if op = MD_MOD
        lda     f:NB_MDREM
.else
        lda     f:NB_MDQ
.endif
        plp
.endmacro

n816_mul16:
        MD16    MD_MUL
        rtl

n816_udiv16:
        MD16    MD_DIV
        rtl

n816_umod16:
        MD16    MD_MOD
        rtl

n816_sdiv16:
        jsr     sprep
        MD16    MD_DIV
        ldx     r2+2
        jmp     sfix16q

n816_smod16:
        jsr     sprep
        MD16    MD_MOD
        ldx     r2+2
        jmp     sfix16r

; Make A and r0 positive; r2+2 bit 0: negate the quotient, bit 1: negate the remainder (the soft helpers' sprep)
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

; A negated if X's bit 0 (the quotient's) or bit 1 (the remainder's) is set
sfix16q:
        cpx     #$0000
        beq     @pos
        cpx     #$0002
        beq     @pos
        eor     #$FFFF
        inc     a
@pos:   rtl

sfix16r:
        cpx     #$0002
        bcc     @pos
        eor     #$FFFF
        inc     a
@pos:   rtl

; 32 bits: A/X op r0. MD32 OP: the unsigned operation on A/X and r0; its result in A/X
.macro  MD32    op
        php
        sei
        sta     f:NB_MDA
        txa
        sta     f:NB_MDA+2
.if op <> MD_MUL
        lda     #$0000                  ; the dividend's high half
        sta     f:NB_MDA+4
        sta     f:NB_MDA+6
        lda     #NB_MD_W32 | NB_MD_DIV
.else
        lda     #NB_MD_W32 | NB_MD_MUL
.endif
        sta     f:NB_MDCTL
        lda     r0
        sta     f:NB_MDB
        lda     r0+2
        sta     f:NB_MDB+2              ; $113 last: it starts
.if op = MD_MOD
        lda     f:NB_MDREM+2
        tax
        lda     f:NB_MDREM
.else
        lda     f:NB_MDQ+2
        tax
        lda     f:NB_MDQ
.endif
        plp
.endmacro

n816_mul32:
        MD32    MD_MUL
        rtl

n816_udiv32:
        MD32    MD_DIV
        rtl

n816_umod32:
        MD32    MD_MOD
        rtl

n816_sdiv32:
        jsr     sprep32
        phy
        lda     r2
        ldx     r2+2
        MD32    MD_DIV
        ply
        cpy     #$0000
        beq     @pos
        cpy     #$0002
        beq     @pos
        jmp     neg32
@pos:   rtl

n816_smod32:
        jsr     sprep32
        phy
        lda     r2
        ldx     r2+2
        MD32    MD_MOD
        ply
        cpy     #$0002
        bcs     neg32
        rtl

; A/X = -A/X
neg32:  eor     #$FFFF
        clc
        adc     #$0001
        tay
        txa
        eor     #$FFFF
        adc     #$0000
        tax
        tya
        rtl

; r2 = |A/X|, r0 = |r0|; Y bit 0: negate the quotient, bit 1: negate the remainder (the soft helpers' sprep32)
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
.else

; A = A * r0 (the low 16 bits, the same signed or not). A pass for each bit of the multiplier, up to its highest
; set: the smaller operand is the multiplier (oocc#92), so an operand below 256 takes 8 passes at most.
n816_mul16:
        cmp     r0
        bcc     @a              ; A < r0: A is the multiplier
        sta     r2
        lda     r0
        sta     r2+2
        lda     #$0000
        bra     @loop
@a:     sta     r2+2
        lda     r0
        sta     r2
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

; r2 = A / r0, r1 = A % r0, unsigned. A dividend below 256 takes 8 passes, not 16 (oocc#92): its high byte, 0,
; would only shift zeros into r1 and the quotient. Not for a divisor of 0, whose quotient's high byte is $FF.
udiv:   stz     r1
        cmp     #$0100
        bcs     @w16
        ldx     r0
        beq     @w16            ; x / 0: as before, $FFFF
        xba                     ; the dividend's low byte to the top
        sta     r2
        ldx     #8
        bra     @loop
@w16:   sta     r2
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

; A/X = A/X * r0 (the low 32 bits); r2 the multiplicand, r1 the product: a pass for each bit of the multiplier,
; r0, up to its highest set. Both operands below $10000 (both high words 0, as each of a 16.16 multiply's four
; products of 16-bit halves is: oocc#113) take mul16x16, unless one is below $100: that one is made the
; multiplier here, 8 passes at most
n816_mul32:
        cpx     #$0000
        bne     @wide
        ldy     r0+2
        bne     @wide
        ldy     r0
        cpy     #$0100
        bcc     @wide           ; the multiplier below $100
        cmp     #$0100
        bcs     mul16x16
        sta     r0              ; the multiplicand below $100: the two swapped
        tya
@wide:  sta     r2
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

; A/X = A * r0, both 16 bits, the product 32 (n816_mul32's when both high words are 0, oocc#113): 16 passes, the
; product shifted right through A (its high word) and r1 (its low), the multiplier's bits shifted out of r1's bottom
; as the product's come in at its top; a pass whose bit is 1 adds the multiplicand to A first, its carry the 17th
; bit that the shift brings in. About 330 cycles, where the 32-bit loop takes up to 16 passes of 32-bit steps.
mul16x16:
        sta     r2              ; the multiplicand
        lda     r0
        sta     r1              ; the multiplier, then the product's low word
        lda     #$0000          ; the product's high word
        ldx     #16
        lsr     r1              ; the first bit into C
@loop:  bcc     @shift
        clc
        adc     r2
@shift: ror     a
        ror     r1
        dex
        bne     @loop
        tax
        lda     r1
        rtl

; r2 = r2 / r0, r1 = r2 % r0, unsigned
;
; A divisor of 1 to $FFFF (oocc#54: the costliest code in the benchmark set's profile was this loop, a third of it
; printf's digits, divided by 10) is divided a word at a time, each word's bits in 16-bit steps: the high word by
; it, then the remainder and the low word, the remainder kept below the divisor, so one word. A high word below the
; divisor skips the first half: its quotient is 0 and it is the remainder. The results are the 32-bit loop's, bit
; for bit: the same long division, done in 16 bits because nothing above them can be set. 0 and a divisor past
; 16 bits take the 32-bit loop (0 gives $FFFFFFFF and the dividend, as before).
udiv32: lda     r0+2
        bne     @long
        lda     r0
        beq     @long
        stz     r1+2
        lda     r2+2
        cmp     r0
        bcs     @high
        sta     r1                      ; high < divisor: the quotient's high word 0, the remainder the high word
        stz     r2+2
        bra     @low
@high:  stz     r1
        ldx     #r2+2                   ; the high word's 16 steps
        jsr     udivw
@low:   ldx     #r2                     ; the low word's
        jsr     udivw
        rts
@long:  stz     r1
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

; The word at 0,x (on the direct page) divided by r0 (1 to $FFFF), r1 (below r0) the remainder so far: the word
; becomes the quotient and r1 the remainder. A step's shifted remainder can reach 17 bits, the carry its 17th; it is
; then at least r0, and the subtraction's 16 bits are right. The 16 steps four to a pass (oocc#101): a pass's count
; and branch are 5 cycles a step in a loop of one, about 60 of a call's 79 saved for 54 bytes more.
.macro  UDIVSTEP
        .local  sub, next
        asl     z:0,x
        rol     r1
        lda     r1
        bcs     sub
        cmp     r0
        bcc     next
sub:    sbc     r0                      ; C is set either way
        sta     r1
        inc     z:0,x                   ; bit 0 is clear after the ASL
next:
.endmacro

udivw:  ldy     #4
udivwp: UDIVSTEP
        UDIVSTEP
        UDIVSTEP
        UDIVSTEP
        dey
        bne     udivwp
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
.endif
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

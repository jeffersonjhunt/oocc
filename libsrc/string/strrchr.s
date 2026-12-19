; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc 1.9: strrchr() in assembly, in place of PDCLib's C (oocc#90): one pass with 8-bit A, the last match's index
; kept in X, about 18 cycles a character against PDCLib's 48 (which found the end, then went back). As PDCLib's, the
; terminating NUL is part of the string: strrchr (s, 0) is its end.
;
; char *strrchr(const char *s, int c): s in A, c at 4,s; the result in A, NULL if c isn't there.
;
; Assembled with __OOCC_LARGE__ defined, the large data model's (spec/abi-65816.md section 9): s in A (low word) and
; X (bank), the result in A and X, the string read by long addressing ([r0],y), so in any bank. Without it, MEDIUM's:
; a bank-0 pointer read through DBR 0. No string is 65,535 bytes long, so X = $FFFF is "no match yet".

        .setcpu "65816"
        .a16
        .i16

.ifdef __OOCC_FAR__
        .export __fstrrchr := _strrchr     ; libsrc/far/: LARGE's, unmarked (spec/abi-65816.md 9.10)
.else
        .export _strrchr
.ifdef __OOCC_LARGE__
        .forceimport __oocc_model_large  ; 24-bit pointers: the large model's (spec/abi-65816.md 9.1)
.else
        .forceimport __oocc_model_medium ; bank-0 pointers: MEDIUM's (spec/abi-65816.md 9.1)
.endif
.endif

r0      = $00                   ; scratch, through D
r1      = $04

        .segment "LIBCODE"

; S1 op: op on the byte at Y from r0's pointer: (r0),y in MEDIUM, [r0],y in LARGE
.macro  S1      op
.ifdef __OOCC_LARGE__
        op      [r0],y
.else
        op      (r0),y
.endif
.endmacro

; RESULT: A (and in LARGE, X) = r0's pointer plus Y; 16-bit A on entry
.macro  RESULT
        tya
        clc
        adc     r0
.ifdef __OOCC_LARGE__
        tay
        lda     r0+2            ; the bank (its high byte 0), and the carry
        adc     #0
        tax
        tya
.endif
.endmacro

_strrchr:
        sta     r0              ; s
.ifdef __OOCC_LARGE__
        stx     r0+2
.endif
        lda     4,s
        sta     r1              ; c: its low byte, as a char
        ldx     #$FFFF          ; no match yet
        ldy     #$FFFF
        sep     #$20
        .a8
loop:   iny
        S1      lda
        beq     nul             ; the end
        cmp     r1
        bne     loop
        tyx                     ; the last match so far
        bra     loop
nul:    lda     r1
        beq     found           ; strrchr (s, 0): the NUL itself
        cpx     #$FFFF
        beq     none
        txy                     ; the last match
found:  rep     #$20
        .a16
        RESULT
        rtl
        .a8
none:   rep     #$20
        .a16
        lda     #0              ; not there: NULL
.ifdef __OOCC_LARGE__
        tax
.endif
        rtl

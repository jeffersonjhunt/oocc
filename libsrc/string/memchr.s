; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc 1.9: memchr() in assembly, in place of PDCLib's C (oocc#90): a byte at a time with 8-bit A, the count in X,
; about 19 cycles a byte against PDCLib's 65.
;
; void *memchr(const void *s, int c, size_t n): s in A, c at 4,s, n at 6,s; the result in A, NULL if c (as an
; unsigned char) isn't in the n bytes.
;
; Assembled with __OOCC_LARGE__ defined, the large data model's (spec/abi-65816.md section 9): s in A (low word) and
; X (bank), the result in A and X, the bytes read by long addressing ([r0],y), so in any bank. Without it, MEDIUM's:
; a bank-0 pointer read through DBR 0.

        .setcpu "65816"
        .a16
        .i16

.ifdef __OOCC_FAR__
        .export __fmemchr := _memchr     ; libsrc/far/: LARGE's, unmarked (spec/abi-65816.md 9.10)
.else
        .export _memchr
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

_memchr:
        sta     r0              ; s
.ifdef __OOCC_LARGE__
        stx     r0+2
.endif
        lda     4,s
        sta     r1              ; c: its low byte, as an unsigned char
        lda     6,s
        beq     none            ; no bytes
        tax                     ; the count
        ldy     #0
        sep     #$20
        .a8
loop:   S1      lda
        cmp     r1
        beq     found
        iny
        dex
        bne     loop
        rep     #$20
        .a16
none:   lda     #0              ; not there: NULL
.ifdef __OOCC_LARGE__
        tax
.endif
        rtl
        .a8
found:  rep     #$20
        .a16
        RESULT
        rtl

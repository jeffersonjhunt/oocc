; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc 1.8: strcpy() in assembly, in place of PDCLib's C (oocc#90): a byte at a time with 8-bit A, about 19 cycles a
; character against PDCLib's 65, the NUL copied too.
;
; char *strcpy(char *s1, const char *s2): s1 in A, s2 at 4,s; s1 returned in A.
;
; Assembled with __OOCC_LARGE__ defined, the large data model's (spec/abi-65816.md section 9): s1 in A (low word) and
; X (bank), s2 at 4,s (4 bytes), s1 returned in A and X, each pointer's bytes reached by long addressing, [r0],y and
; [r1],y, so in any bank. Without it, MEDIUM's: bank-0 pointers through DBR 0.

        .setcpu "65816"
        .a16
        .i16

.ifdef __OOCC_FAR__
        .export __fstrcpy := _strcpy     ; libsrc/far/: LARGE's, unmarked (spec/abi-65816.md 9.10)
.else
        .export _strcpy
.ifdef __OOCC_LARGE__
        .forceimport __oocc_model_large  ; 24-bit pointers: the large model's (spec/abi-65816.md 9.1)
.else
        .forceimport __oocc_model_medium ; bank-0 pointers: MEDIUM's (spec/abi-65816.md 9.1)
.endif
.endif

r0      = $00                   ; scratch, through D
r1      = $04

        .segment "LIBCODE"

_strcpy:
        sta     r0              ; s1
.ifdef __OOCC_LARGE__
        stx     r0+2
        lda     6,s
        sta     r1+2            ; s2's bank
.endif
        lda     4,s
        sta     r1              ; s2
        ldy     #$FFFF
        sep     #$20
        .a8
.ifdef __OOCC_LARGE__
loop:   iny
        lda     [r1],y
        sta     [r0],y
        bne     loop
        rep     #$20
        .a16
        lda     r0
        ldx     r0+2
.else
loop:   iny
        lda     (r1),y
        sta     (r0),y
        bne     loop
        rep     #$20
        .a16
        lda     r0
.endif
        rtl

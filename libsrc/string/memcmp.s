; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc C3(a): memcmp() for the native 65816 back end (plans/c3-optimiser.md), in place of PDCLib's C: a byte at a
; time with 8-bit A, about 20 cycles a byte; the result, as PDCLib's, the difference of the first bytes that
; differ, as unsigned chars.
;
; int memcmp(const void *s1, const void *s2, size_t n): s1 in A, s2 at 4,s, n at 6,s.
;
; C4(c): assembled with __OOCC_LARGE__ defined, the large data model's (spec/abi-65816.md section 9): s1 in A (low
; word) and X (bank), s2 at 4,s (4 bytes), n at 8,s, each pointer's bytes read by long addressing, [r0],y and
; [r1],y, so in any bank. Without it, MEDIUM's: bank-0 pointers read through DBR 0.

        .setcpu "65816"
        .a16
        .i16

.ifdef __OOCC_FAR__
        .export __fmemcmp := _memcmp     ; libsrc/far/: LARGE's, unmarked (spec/abi-65816.md 9.10)
.else
        .export _memcmp
.ifdef __OOCC_LARGE__
        .forceimport __oocc_model_large  ; 24-bit pointers: the large model's (spec/abi-65816.md 9.1)
.else
        .forceimport __oocc_model_medium ; bank-0 pointers: MEDIUM's (spec/abi-65816.md 9.1)
.endif
.endif

r0      = $00                   ; scratch, through D
r1      = $04

        .segment "LIBCODE"

; S1 op, S2 op: op on s1's (s2's) byte at Y: (r0),y and (r1),y in MEDIUM, [r0],y and [r1],y in LARGE
.macro  S1      op
.ifdef __OOCC_LARGE__
        op      [r0],y
.else
        op      (r0),y
.endif
.endmacro
.macro  S2      op
.ifdef __OOCC_LARGE__
        op      [r1],y
.else
        op      (r1),y
.endif
.endmacro

.ifdef __OOCC_LARGE__
_memcmp:
        sta     r0              ; s1
        stx     r0+2
        lda     4,s
        sta     r1              ; s2
        lda     6,s
        sta     r1+2
        lda     8,s
        beq     same            ; no bytes
.else
_memcmp:
        sta     r0              ; s1
        lda     4,s
        sta     r1              ; s2
        lda     6,s
        beq     same            ; no bytes
.endif
        tax                     ; the count
        ldy     #0
        sep     #$20
        .a8
loop:   S1     lda
        S2     cmp
        bne     differ
        iny
        dex
        bne     loop
        rep     #$20
        .a16
same:   lda     #0
        rtl
        .a8
differ: rep     #$20
        .a16
        S2     lda
        and     #$00FF
        sta     r1              ; s2's byte (r1 no longer needed as a pointer)
        S1     lda
        and     #$00FF
        sec
        sbc     r1              ; s1's less s2's
        rtl

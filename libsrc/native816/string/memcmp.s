; oocc C3(a): memcmp() for the native 65816 back end (plans/c3-optimiser.md), in place of PDCLib's C: a byte at a
; time with 8-bit A, about 20 cycles a byte; the result, as PDCLib's, the difference of the first bytes that
; differ, as unsigned chars.
;
; int memcmp(const void *s1, const void *s2, size_t n): s1 in A, s2 at 4,s, n at 6,s.

        .setcpu "65816"
        .a16
        .i16

        .export _memcmp
        .forceimport __oocc_model_small  ; bank-0 pointers: the small model's (spec/abi-65816.md 9.1)

r0      = $00                   ; scratch, through D
r1      = $04

        .segment "LIBCODE"

_memcmp:
        sta     r0              ; s1
        lda     4,s
        sta     r1              ; s2
        lda     6,s
        beq     same            ; no bytes
        tax                     ; the count
        ldy     #0
        sep     #$20
        .a8
loop:   lda     (r0),y
        cmp     (r1),y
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
        lda     (r1),y
        and     #$00FF
        sta     r1              ; s2's byte
        lda     (r0),y
        and     #$00FF
        sec
        sbc     r1              ; s1's less s2's
        rtl

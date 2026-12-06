; oocc C3(a): memmove() for the native 65816 back end (plans/c3-optimiser.md), in place of PDCLib's C: a block
; move upward (MVN) when the destination is below the source, downward from the ends (MVP) when it is above, so
; an overlap is copied before it is overwritten. 7 cycles a byte; bank 0 to bank 0, DBR left 0.
;
; void *memmove(void *s1, const void *s2, size_t n): s1 in A, s2 at 4,s, n at 6,s; s1 returned in A.

        .setcpu "65816"
        .a16
        .i16

        .export _memmove
        .forceimport __oocc_model_small  ; bank-0 pointers: the small model's (spec/abi-65816.md 9.1)

r0      = $00                   ; scratch, through D

        .segment "LIBCODE"

_memmove:
        sta     r0              ; s1, the result
        lda     6,s
        beq     done            ; no bytes
        lda     r0
        cmp     4,s
        beq     done            ; the same place
        bcs     down            ; s1 above s2: from the ends down
        tay                     ; Y = s1
        lda     4,s
        tax                     ; X = s2
        lda     6,s
        dec     a
        mvn     #$00,#$00
        bra     done
down:   lda     6,s
        dec     a               ; n - 1
        clc
        adc     r0
        tay                     ; Y = s1's last byte
        lda     6,s
        dec     a
        clc
        adc     4,s
        tax                     ; X = s2's last byte
        lda     6,s
        dec     a
        mvp     #$00,#$00       ; A+1 bytes from X down to Y down
done:   lda     r0
        rtl

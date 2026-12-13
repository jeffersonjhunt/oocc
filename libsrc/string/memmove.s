; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc C3(a): memmove() for the native 65816 back end (plans/c3-optimiser.md), in place of PDCLib's C: a block
; move upward (MVN) when the destination is below the source, downward from the ends (MVP) when it is above, so
; an overlap is copied before it is overwritten. 7 cycles a byte; bank 0 to bank 0, DBR left 0.
;
; void *memmove(void *s1, const void *s2, size_t n): s1 in A, s2 at 4,s, n at 6,s; s1 returned in A.
;
; C4(c): assembled with __OOCC_LARGE__ defined, the large data model's (spec/abi-65816.md section 9): s1 in A (low
; word) and X (bank), s2 at 4,s (4 bytes), n at 8,s, s1 returned in A and X; MVN or MVP through a stub built on the
; stack (farmove.inc), between any two banks. Objects in different banks can't overlap (no object crosses a bank),
; so they are moved upward; in one bank, the direction is chosen as above.

        .setcpu "65816"
        .a16
        .i16

.ifdef __OOCC_FAR__
        .export __fmemmove := _memmove   ; libsrc/far/: LARGE's, unmarked (spec/abi-65816.md 9.10)
.else
        .export _memmove
.ifdef __OOCC_LARGE__
        .forceimport __oocc_model_large  ; 24-bit pointers: the large model's (spec/abi-65816.md 9.1)
.else
        .forceimport __oocc_model_medium ; bank-0 pointers: MEDIUM's (spec/abi-65816.md 9.1)
.endif
.endif

r0      = $00                   ; scratch, through D

        .segment "LIBCODE"

.ifdef __OOCC_LARGE__
        .include "farmove.inc"
r2      = $08

_memmove:
        tay                     ; Y = s1, the destination
        sta     r0              ; s1, the result
        stx     r0+2
        lda     8,s
        beq     done            ; no bytes
        lda     6,s
        cmp     r0+2
        bne     up              ; another bank: no overlap
        lda     r0
        cmp     4,s
        beq     done            ; the same place
        bcs     down            ; s1 above s2: from the ends down
up:     phb
        lda     7,s             ; s2's bank
        STUB    $54, back       ; MVN s1's bank, s2's
        lda     15,s
        tax                     ; X = s2
        lda     19,s
        dec     a
        rtl                     ; to the stub: A+1 bytes from X up to Y up
down:   phb
        lda     7,s             ; s2's bank, the same as s1's
        STUB    $44, back       ; MVP
        lda     19,s
        dec     a
        sta     r2              ; n - 1
        clc
        adc     r0
        tay                     ; Y = s1's last byte
        lda     r2
        clc
        adc     15,s
        tax                     ; X = s2's last byte
        lda     r2
        rtl                     ; to the stub: A+1 bytes from X down to Y down
back:   LEAVE                   ; the stub off, DBR back
done:   lda     r0
        ldx     r0+2
        rtl
.else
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
.endif

; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc C3(a): memcpy() for the native 65816 back end (plans/c3-optimiser.md), in place of PDCLib's C: a block
; move, 7 cycles a byte. All C data is in bank 0 (spec/abi-65816.md), so the move is bank 0 to bank 0 and leaves
; DBR 0, as it found it.
;
; void *memcpy(void *s1, const void *s2, size_t n): s1 in A, s2 at 4,s, n at 6,s; s1 returned in A.
;
; C4(c): assembled with __OOCC_LARGE__ defined, the large data model's (spec/abi-65816.md section 9): s1 in A (low
; word) and X (bank), s2 at 4,s (4 bytes), n at 8,s, s1 returned in A and X; the move is between any two banks, by
; MVN through a stub built on the stack (farmove.inc), and DBR is given back as it was.

        .setcpu "65816"
        .a16
        .i16

.ifdef __OOCC_FAR__
        .export __fmemcpy := _memcpy     ; libsrc/far/: LARGE's, unmarked (spec/abi-65816.md 9.10)
.else
        .export _memcpy
.ifdef __OOCC_LARGE__
        .forceimport __oocc_model_large  ; 24-bit pointers: the large model's (spec/abi-65816.md 9.1)
.else
        .forceimport __oocc_model_medium ; bank-0 pointers: MEDIUM's (spec/abi-65816.md 9.1)
.endif
.endif

        .segment "LIBCODE"

.ifdef __OOCC_LARGE__
        .include "farmove.inc"
r0      = $00                   ; scratch, through D

_memcpy:
        tay                     ; Y = s1, the destination
        sta     r0              ; s1, returned
        stx     r0+2
        lda     8,s
        beq     done            ; no bytes (MVN's count of 0 means one)
        phb
        lda     7,s             ; s2's bank
        STUB    $54, back       ; MVN s1's bank, s2's
        lda     15,s
        tax                     ; X = s2, the source
        lda     19,s
        dec     a               ; n - 1
        rtl                     ; to the stub: A+1 bytes from X up to Y up
back:   LEAVE                   ; the stub off, DBR back
done:   lda     r0
        ldx     r0+2
        rtl
.else
_memcpy:
        tay                     ; Y = s1, MVN's destination
        lda     4,s
        tax                     ; X = s2, its source
        lda     6,s
        beq     done            ; no bytes (MVN's count of 0 means one)
        dec     a
        phy
        mvn     #$00,#$00       ; A+1 bytes from X up to Y up
        ply
done:   tya
        rtl
.endif

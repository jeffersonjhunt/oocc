; oocc C3(a): memcpy() for the native 65816 back end (plans/c3-optimiser.md), in place of PDCLib's C: a block
; move, 7 cycles a byte. All C data is in bank 0 (spec/abi-65816.md), so the move is bank 0 to bank 0 and leaves
; DBR 0, as it found it.
;
; void *memcpy(void *s1, const void *s2, size_t n): s1 in A, s2 at 4,s, n at 6,s; s1 returned in A.

        .setcpu "65816"
        .a16
        .i16

        .export _memcpy
        .forceimport __oocc_model_small  ; bank-0 pointers: the small model's (spec/abi-65816.md 9.1)

        .segment "LIBCODE"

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

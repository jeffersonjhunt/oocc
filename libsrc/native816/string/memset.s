; oocc C3(a): memset() for the native 65816 back end (plans/c3-optimiser.md), in place of PDCLib's C: the first
; byte stored, then spread through the rest by a block move from each byte to the next, 7 cycles a byte; bank 0,
; DBR left 0.
;
; void *memset(void *s, int c, size_t n): s in A, c at 4,s, n at 6,s; s returned in A.

        .setcpu "65816"
        .a16
        .i16

        .export _memset
        .forceimport __oocc_model_small  ; bank-0 pointers: the small model's (spec/abi-65816.md 9.1)

        .segment "LIBCODE"

_memset:
        tax                     ; X = s
        lda     6,s
        beq     done            ; no bytes
        sep     #$20
        .a8
        lda     4,s             ; (unsigned char) c
        sta     a:0,x
        rep     #$20
        .a16
        lda     6,s
        dec     a               ; the bytes after the first
        beq     done
        dec     a               ; MVN's count, one less
        phx
        txy
        iny                     ; to s + 1 from s, a byte behind
        mvn     #$00,#$00
        plx
done:   txa
        rtl

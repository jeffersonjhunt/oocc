; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc C3(a): memset() for the native 65816 back end (plans/c3-optimiser.md), in place of PDCLib's C: the first
; byte stored, then spread through the rest by a block move from each byte to the next, 7 cycles a byte; bank 0,
; DBR left 0.
;
; void *memset(void *s, int c, size_t n): s in A, c at 4,s, n at 6,s; s returned in A.
;
; C4(c): assembled with __OOCC_LARGE__ defined, the large data model's (spec/abi-65816.md section 9): s in A (low
; word) and X (bank), c at 4,s, n at 6,s, s returned in A and X; the first byte stored by [r0], the rest spread by
; MVN within s's bank through a stub built on the stack (farmove.inc), and DBR given back as it was.

        .setcpu "65816"
        .a16
        .i16

.ifdef __OOCC_FAR__
        .export __fmemset := _memset     ; libsrc/far/: LARGE's, unmarked (spec/abi-65816.md 9.10)
.else
        .export _memset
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

_memset:
        sta     r0              ; s, returned
        stx     r0+2
        lda     6,s
        beq     done            ; no bytes
        sep     #$20
        .a8
        lda     4,s             ; (unsigned char) c
        sta     [r0]
        rep     #$20
        .a16
        lda     6,s
        dec     a               ; the bytes after the first
        beq     done
        phb
        lda     r0+2            ; s's bank, both ways
        STUB    $54, back
        ldx     r0
        txy
        iny                     ; to s + 1 from s, a byte behind
        lda     17,s
        dec     a
        dec     a               ; MVN's count: n - 1 bytes, one less
        rtl                     ; to the stub
back:   LEAVE                   ; the stub off, DBR back
done:   lda     r0
        ldx     r0+2
        rtl
.else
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
.endif

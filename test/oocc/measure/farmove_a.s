; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc C4(c): the far memcpy measurement (plans/c4-large-data.md, C4(c) point 5), built by farmove.sh: answer 4
; (a), a stub in the data bank whose banks are rewritten per call (not safe if an interrupt handler copies while
; another copy is under way). Tightened as farmove_c.s is (Y set first).
        .setcpu "65816"
        .a16
        .i16
        .export _memcpy
        .forceimport __oocc_model_large
r0      = $00
        .segment "LIBCODE"
_memcpy:
        tay                     ; Y = s1, the destination
        sta     r0
        stx     r0+2
        lda     8,s
        beq     done
        phb
        lda     7,s             ; s2's bank
        xba
        ora     r0+2            ; s1's bank below it: MVN's operands as they lie
        sta     a:.loword(stub+1)       ; through DBR: the data bank, the stub's
        lda     5,s
        tax
        lda     9,s
        dec     a
        jsl     f:stub
        plb
done:   lda     r0
        ldx     r0+2
        rtl
        .data
stub:   .byte   $54, 0, 0, $6B  ; MVN dst,src; RTL

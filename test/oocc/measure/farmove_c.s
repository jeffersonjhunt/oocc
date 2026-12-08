; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc C4(c): the far memcpy measurement, built by farmove.sh: answer 4 (c) tightened: the stub on the stack is
; MVN and then JML back (7 bytes), entered by RTL to its address less 1; no return frame for it, and it is taken
; off by one add to S. 6 cycles a call fewer than the library's (string/farmove.inc), the same per byte.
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
        pea     ^back * $100 + >back    ; JML back: its high byte and bank
        pea     <back * $100 + $5C      ; JML, its low byte
        lda     11,s            ; s2's bank
        xba
        ora     r0+2            ; s1's below it, as MVN's operands lie
        pha
        pea     $5400           ; MVN, after the bank (0) of the address RTL takes
        tsc
        inc     a               ; the stub's address less 1
        pha
        lda     15,s
        tax                     ; X = s2
        lda     19,s
        dec     a
        rtl                     ; into the stub: MVN, then JML back
back:   tsc
        clc
        adc     #7              ; the stub off
        tcs
        plb
done:   lda     r0
        ldx     r0+2
        rtl

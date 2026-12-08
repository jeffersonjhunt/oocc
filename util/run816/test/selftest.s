; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; run816's self-test (oocc C0, U4): a hand-written 65816 program, called by JSL with 16-bit registers.
; It prints a line through the ACIA, calls a routine in bank 2 by JSL, which reads its two arguments by
; stack-relative addressing and returns their sum, and returns that sum, 42, as its exit code.
; Assembled with -D WRONG, it returns 43: ci/check-run816.sh must reject that build. With -D TRAP it runs a BRK
; (run816: 255, "trapped"), and with -D SPIN it never returns (run816 -x: 254).

        .p816
        .smart  -

ACIA    = $F000                 ; bank 0: DBR is 0 when run816 calls us

        .segment "CODE"
        .a16
        .i16
entry:
.ifdef TRAP
        brk
        .byte   0
.endif
.ifdef SPIN
@spin:  bra     @spin
.endif
        sep     #$20
        .a8
        ldx     #0
@print: lda     f:message,x     ; long: our bank is 1, the data bank is 0
        beq     @sum
        sta     ACIA
        inx
        bra     @print
@sum:   rep     #$20
        .a16
        pea     40              ; the second argument, pushed first
        pea     2
        jsl     far_add         ; into bank 2
        plx                     ; drop the two arguments
        plx
.ifdef WRONG
        inc     a
.endif
        rtl                     ; A = 42: the exit code

        .segment "RODATA"
message:
        .byte   "run816 self-test: native, JSL to bank 2, stack-relative", 10, 0

        .segment "FAR": far
; far_add: A = the two 16-bit arguments' sum. After the JSL, 1,s-3,s are the return address, 4,s the last
; argument pushed, 6,s the first.
        .a16
far_add:
        lda     4,s
        clc
        adc     6,s
        rtl

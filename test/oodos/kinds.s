; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc C6(a): every relocation ld65's .816 writer makes (src/ld65/o816.c), for test/oodos/ld65.sh: linked by ld65
; with FORMAT o816 (kinds.cfg) and by mk816.py from ld65's per-segment links (kinds-mk.cfg), the two must agree.
        .setcpu "65816"
        .a16
        .i16
        .export start
        .segment "CODE"
start:  jsl     f:far           ; long, to CODE2
        lda     #.loword(msg)   ; a word's high byte, to DATA
        ldy     #^msg           ; a word's low byte a bank
        lda     a:var
        ldx     #>msg           ; a word's low byte a high byte
        pea     .loword(tab)
        pea     ^back * $100 + >back    ; a high byte with the bank above it (farmove.inc's JML)
        pea     <back * $100 + $5C
back:   jml     f:start         ; long, to its own segment
        rtl
        .segment "CODE2"
far:    lda     #<msg           ; a low byte: none
        lda     #.loword(far)
        .byte   >msg, 0, ^msg   ; a byte's high byte, a byte's bank (apart: mk816.py reads a high byte with a bank
                                ; byte after it as a long address, whichever fields they are)
        rtl
        .segment "RODATA"
msg:    .byte   "hi", 0
tab:    .faraddr far
        .byte   0
        .addr   msg
        .dword  var             ; long, its fourth byte as it is
        .word   tab - msg       ; a difference: a constant
        .segment "DATA"
var:    .word   5
ptr:    .faraddr var
        .byte   0
        .segment "BSS"
buf:    .res    300

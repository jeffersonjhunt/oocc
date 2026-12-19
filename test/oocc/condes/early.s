; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc#116: main.c's test, its assembly: a constructor of priority 20, above C's (7), so it must run first; and a
; record for the far data table (data.cfg's CONDES type 3), in a code bank, which only a 24-bit entry reaches.
        .setcpu "65816"
        .a16
        .i16
        .import _cons_note
        .import __CONDES_DATA_COUNT__
        .export _condes_data_n
        .constructor _early, 20
        .condes _rec1, 3

        .segment "CODE"
_early: lda     #'E'
        jsl     f:_cons_note
        rtl

        .segment "CODE2"
_rec1:  .asciiz "r1"

        .rodata
_condes_data_n:
        .word   __CONDES_DATA_COUNT__

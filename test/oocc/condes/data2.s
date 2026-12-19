; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc#116: main.c's test, the far data table's second record (data.cfg's CONDES type 3), in another code bank.
        .setcpu "65816"
        .condes _rec2, 3

        .segment "CODE3"
_rec2:  .asciiz "r2"

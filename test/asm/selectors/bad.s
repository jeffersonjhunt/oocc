; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; check.py's refused names: assembled with -D DEFINES (a module defining a selector) or -D BADNAME (`_x').
        .setcpu "65816"
        .segment "CODE"
.ifdef DEFINES
        .export __sel_count
__sel_count = 8
.endif
.ifdef BADNAME
        .import __sel_set_x
        .word   __sel_set_x
.endif

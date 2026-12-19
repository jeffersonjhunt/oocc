; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; check.py's library member, pulled in by a.s: a selector of a.s's and one no module names.
        .setcpu "65816"
        .export libentry
        .import __sel_free, __sel_zone
        .segment "CODE"
libentry:
        .word   __sel_free, __sel_zone

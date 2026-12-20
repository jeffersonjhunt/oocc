; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc 2.0's groundwork (oocc#118, doc/design/objc-message-send.md section 4): the table of categories, and the
; constructor that links them. ld65 lists every category record a module marks with .CONDES type 6 in a table of
; 4-byte far pointers, __OBJC_CATTAB__ (a config's CONDES line: doc/guide/ld65.md), in a segment of any bank.
; __objc_load, a constructor of priority 32 (before any of C's, 7), calls _objc_link (lookup.c), which links each
; category into its class's state record before main(). Model-free: the table is reached by long addressing only.

        .setcpu "65816"
        .a16
        .i16
        .export __objc_cattab
        .constructor __objc_load, 32
        .import __objc_link, __OBJC_CATTAB__

        .segment "LIBCODE"

; The constructor
__objc_load:
        jml     __objc_link

; const struct objc_category __far * const __far *_objc_cattab (void): the table's far address, in A and X
__objc_cattab:
        lda     #.loword(__OBJC_CATTAB__)
        ldx     #^__OBJC_CATTAB__
        rtl

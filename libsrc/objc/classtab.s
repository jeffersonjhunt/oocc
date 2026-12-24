; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc 2.0's groundwork (oocc#118, doc/design/objc-message-send.md section 4): the table of classes. ld65 lists every
; class record a module marks with .CONDES type 5 in a table of 4-byte far pointers, __OBJC_CLASSTAB__ (a config's
; CONDES line: doc/guide/ld65.md), in a segment of any bank, read where it lies: by getclass.c, and once before main()
; by load.c, which sends +load (oocc#183). Model-free: the table is reached by long addressing only.

        .setcpu "65816"
        .a16
        .i16
        .export __objc_classtab
        .import __OBJC_CLASSTAB__

        .segment "LIBCODE"

; Class const __far *_objc_classtab (void): the table's far address, in A and X
__objc_classtab:
        lda     #.loword(__OBJC_CLASSTAB__)
        ldx     #^__OBJC_CLASSTAB__
        rtl

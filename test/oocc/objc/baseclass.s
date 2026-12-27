; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; What C can't write: the far addresses of base.m's classes, Base and Other, for main.c and api.c. Their records,
; their category Late's and their protocols' are the front end's (oocc#186, oocc#187); subclass.s has asub.m's.

        .setcpu "65816"
        .a16
        .i16
        .export _BaseClass, _OtherClass
        .import __OBJC_CLASS_Base, __OBJC_CLASS_Other

; A 4-byte far pointer
.macro  far     addr
        .faraddr addr
        .byte   0
.endmacro

        .segment "RODATA"

; const Class BaseClass, OtherClass
_BaseClass:
        far     __OBJC_CLASS_Base
_OtherClass:
        far     __OBJC_CLASS_Other

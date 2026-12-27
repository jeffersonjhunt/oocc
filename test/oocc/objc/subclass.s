; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; What C can't write, as baseclass.s's: the far addresses of asub.m's classes, ASub, Plain, Counter and Tally. Their
; records are the front end's (oocc#186); so are sub.m's category Extra's and its protocols' (oocc#187).

        .setcpu "65816"
        .a16
        .i16
        .export _SubClass, _PlainClass, _CounterClass, _TallyClass
        .import __OBJC_CLASS_ASub, __OBJC_CLASS_Plain, __OBJC_CLASS_Counter, __OBJC_CLASS_Tally

.macro  far     addr
        .faraddr addr
        .byte   0
.endmacro

        .segment "RODATA"

; const Class SubClass (ASub), PlainClass, CounterClass, TallyClass
_SubClass:
        far     __OBJC_CLASS_ASub
_PlainClass:
        far     __OBJC_CLASS_Plain
_CounterClass:
        far     __OBJC_CLASS_Counter
_TallyClass:
        far     __OBJC_CLASS_Tally

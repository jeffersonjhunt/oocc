; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; sub.c's classes, as baseclass.s's are written, in a module of their own: Sub, a subclass of baseclass.s's Base,
; with its metaclass; and Extra, a category of Base (24 bytes, in OBJC_CONST, listed in ld65's table of categories,
; .CONDES type 6), whose state is in BSS. And what C can't write: Sub's far address, and the super sends of Sub's
; methods (Y the low word of the class to search from).

        .setcpu "65816"
        .a16
        .i16
        .export _SubMeta, _SubClass, _super_add, _super_point
        .condes _Sub, 5
        .condes _Base_Extra, 6
        .import _Base, _BaseMeta
        .import _sub_add, _sub_twice, _sub_point, _extra_kind, _extra_triple, _extra_version
        .import __sel_add_C, __sel_twice_C, __sel_point_C, __sel_kind_C, __sel_triple_C, __sel_version_C
        .import __objc_msgSendSuper, __objc_msgSendSuper_stk

.macro  far     addr
        .faraddr addr
        .byte   0
.endmacro

.macro  class   isa, super, name, methods, count, size, state
        far     isa
        far     super
        far     name
        far     methods
        .word   count, size
        far     state
.endmacro

.macro  method  sel, imp
        .word   sel
        far     imp
.endmacro

.macro  state   cls
        .word   0
        far     cls
        far     0
.endmacro

; A category (24 bytes): its class, name, instance methods and their count, class methods and their count, state
.macro  category cls, name, methods, count, cmethods, ccount, state
        far     cls
        far     name
        far     methods
        .word   count
        far     cmethods
        .word   ccount
        far     state
.endmacro

        .segment "OBJC_CLASS"

_SubMeta:
        class   _BaseMeta, _BaseMeta, subname, 0, 0, 0, substate
_Sub:   class   _SubMeta, _Base, subname, subim, 3, 4, substate

        .segment "OBJC_CONST"

subim:  method  __sel_add_C, _sub_add
        method  __sel_twice_C, _sub_twice
        method  __sel_point_C, _sub_point

_Base_Extra:
        category _Base, extraname, extraim, 2, extracm, 1, extrastate
extraim:
        method  __sel_kind_C, _extra_kind
        method  __sel_triple_C, _extra_triple
extracm:
        method  __sel_version_C, _extra_version

subname:
        .asciiz "Sub"
extraname:
        .asciiz "Extra"

        .segment "DATA"

substate:
        state   _Sub

        .segment "BSS"

extrastate:
        .res    4               ; the next category of Base

        .segment "RODATA"

; const Class SubClass
_SubClass:
        far     _Sub

        .segment "CODE"

; int super_add (id self, SEL sel, int x): [super add:x] from Sub's methods
_super_add:
        ldy     #.loword(_Base)
        jml     __objc_msgSendSuper

; struct pt super_point (id self, SEL sel, int k): [super point:k] from Sub's
_super_point:
        ldy     #.loword(_Base)
        jml     __objc_msgSendSuper_stk

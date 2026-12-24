; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; sub.c's classes, as baseclass.s's are written, in a module of their own: Sub, a subclass of baseclass.s's Base, with
; its metaclass, and a +load of its own; and Extra, a category of Base (30 bytes, in OBJC_CONST, listed in ld65's table
; of categories, .CONDES type 6), whose state is in BSS, which adds a +load and two protocols to Base: Tripling, a
; protocol of this module's (triple:), and baseclass.s's Root (oocc#183). And what C can't write: Sub's and Tripling's
; (and a second copy of Root's) far addresses, and the super sends of Sub's methods (Y the low word of the class to
; search from). Plain, a subclass of Base with no methods and no +load, whose +load Base's must not be sent for
; (oocc#183). Sub and Plain are listed at priority 1, so that ld65's table of classes, sorted by priority and then by
; name, both increasing, has them before Base: +load must still go to Base first.

        .setcpu "65816"
        .a16
        .i16
        .export _SubMeta, _SubClass, _PlainClass, _TriplingProtocol, _RootCopyProtocol, _super_add, _super_point
        .forceimport __objc_abi_2       ; the records' layout: spec/abi-65816.md section 14
        .condes _Sub, 5, 1              ; before Base in the table (above)
        .condes _Plain, 5, 1
        .condes _Base_Extra, 6
        .import _Base, _BaseMeta, _Root
        .import _sub_add, _sub_twice, _sub_point, _sub_load, _extra_kind, _extra_triple, _extra_version, _extra_load
        .import __sel_add_C, __sel_twice_C, __sel_point_C, __sel_kind_C, __sel_triple_C, __sel_version_C, __sel_load
        .import __objc_msgSendSuper, __objc_msgSendSuper_stk

.macro  far     addr
        .faraddr addr
        .byte   0
.endmacro

.macro  class   isa, super, name, methods, count, size, state, protos, pcount
        far     isa
        far     super
        far     name
        far     methods
        .word   count, size
        far     state
        far     protos
        .word   pcount
.endmacro

.macro  protocol name, protos, pcount, m, mc, cm, cmc, om, omc, ocm, ocmc
        far     0
        far     name
        far     protos
        .word   pcount
        far     m
        .word   mc
        far     cm
        .word   cmc
        far     om
        .word   omc
        far     ocm
        .word   ocmc
        .word   42, 0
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

; A category (30 bytes): its class, name, instance methods and their count, class methods and their count, state,
; the protocols it adds and their count
.macro  category cls, name, methods, count, cmethods, ccount, state, protos, pcount
        far     cls
        far     name
        far     methods
        .word   count
        far     cmethods
        .word   ccount
        far     state
        far     protos
        .word   pcount
.endmacro

        .segment "OBJC_CLASS"

_SubMeta:
        class   _BaseMeta, _BaseMeta, subname, subcm, 1, 0, substate, 0, 0
_Sub:   class   _SubMeta, _Base, subname, subim, 3, 4, substate, 0, 0
_PlainMeta:
        class   _BaseMeta, _BaseMeta, plainname, 0, 0, 0, plainstate, 0, 0
_Plain: class   _PlainMeta, _Base, plainname, 0, 0, 4, plainstate, 0, 0

        .segment "OBJC_CONST"

subcm:  method  __sel_load, _sub_load
subim:  method  __sel_add_C, _sub_add
        method  __sel_twice_C, _sub_twice
        method  __sel_point_C, _sub_point

_Base_Extra:
        category _Base, extraname, extraim, 2, extracm, 2, extrastate, extraprotos, 2
extraim:
        method  __sel_kind_C, _extra_kind
        method  __sel_triple_C, _extra_triple
extracm:
        method  __sel_version_C, _extra_version
        method  __sel_load, _extra_load
extraprotos:
        far     _Tripling
        far     _Root

; Tripling: triple:
_Tripling:
        protocol triplingname, 0, 0, triplingm, 1, 0, 0, 0, 0, 0, 0
triplingm:
        .word   __sel_triple_C

subname:
        .asciiz "Sub"
plainname:
        .asciiz "Plain"
extraname:
        .asciiz "Extra"
triplingname:
        .asciiz "Tripling"

; A second copy of baseclass.s's Root, as a module of its own may write it (spec/abi-65816.md section 14): the same
; protocol by its name, at another address (oocc#184)
rootcopy:
        protocol rootcopyname, 0, 0, rootcopym, 1, 0, 0, 0, 0, 0, 0
rootcopym:
        .word   __sel_kind_C
rootcopyname:
        .asciiz "Root"

        .segment "DATA"

substate:
        state   _Sub
plainstate:
        state   _Plain

        .segment "BSS"

extrastate:
        .res    4               ; the next category of Base

        .segment "RODATA"

; const Class SubClass, PlainClass
_SubClass:
        far     _Sub
_PlainClass:
        far     _Plain

; const Proto TriplingProtocol
_TriplingProtocol:
        far     _Tripling
_RootCopyProtocol:
        far     rootcopy

        .segment "CODE"

; int super_add (id self, SEL sel, int x): [super add:x] from Sub's methods
_super_add:
        ldy     #.loword(_Base)
        jml     __objc_msgSendSuper

; struct pt super_point (id self, SEL sel, int k): [super point:k] from Sub's
_super_point:
        ldy     #.loword(_Base)
        jml     __objc_msgSendSuper_stk

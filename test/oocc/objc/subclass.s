; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; What asub.m's classes need that the front end doesn't write yet, as baseclass.s's: ASub, Plain, Counter and Tally
; are asub.m's, their records the front end's (oocc#186). Extra, a category of Base (30 bytes, in OBJC_CONST, listed
; in ld65's table of categories, .CONDES type 6), whose state is in BSS, which adds a +load and two protocols to Base:
; Tripling, a protocol of this module's (triple:), and baseclass.s's Root (oocc#183). And what C can't write: ASub's,
; Plain's, Counter's, Tally's and Tripling's (and a second copy of Root's) far addresses, and the super sends of
; ASub's methods (Y the low word of the class to search from), until step E writes them.

        .setcpu "65816"
        .a16
        .i16
        .export _SubClass, _PlainClass, _CounterClass, _TallyClass, _TriplingProtocol, _RootCopyProtocol
        .export _super_add, _super_point
        .forceimport __objc_abi_2       ; the records' layout: spec/abi-65816.md section 14
        .condes _Base_Extra, 6
        .import __OBJC_CLASS_Base, __OBJC_CLASS_ASub, __OBJC_CLASS_Plain, __OBJC_CLASS_Counter, __OBJC_CLASS_Tally
        .import __OBJC_PROTOCOL_Root
        .import _extra_kind, _extra_triple, _extra_version, _extra_load
        .import __sel_kind_C, __sel_triple_C, __sel_version_C, __sel_load
        .import __objc_msgSendSuper, __objc_msgSendSuper_stk

.macro  far     addr
        .faraddr addr
        .byte   0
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

        .segment "OBJC_CONST"

_Base_Extra:
        category __OBJC_CLASS_Base, extraname, extraim, 2, extracm, 2, extrastate, extraprotos, 2
extraim:
        method  __sel_kind_C, _extra_kind
        method  __sel_triple_C, _extra_triple
extracm:
        method  __sel_version_C, _extra_version
        method  __sel_load, _extra_load
extraprotos:
        far     _Tripling
        far     __OBJC_PROTOCOL_Root

; Tripling: triple:
_Tripling:
        protocol triplingname, 0, 0, triplingm, 1, 0, 0, 0, 0, 0, 0
triplingm:
        .word   __sel_triple_C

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

        .segment "BSS"

extrastate:
        .res    4               ; the next category of Base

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

; const Proto TriplingProtocol
_TriplingProtocol:
        far     _Tripling
_RootCopyProtocol:
        far     rootcopy

        .segment "CODE"

; int super_add (id self, SEL sel, int x): [super add:x] from ASub's methods
_super_add:
        ldy     #.loword(__OBJC_CLASS_Base)
        jml     __objc_msgSendSuper

; struct pt super_point (id self, SEL sel, int k): [super point:k] from ASub's
_super_point:
        ldy     #.loword(__OBJC_CLASS_Base)
        jml     __objc_msgSendSuper_stk

; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; main.c's classes, as oocc's Objective-C front end is to write them (doc/design/objc-message-send.md section 4,
; spec/abi-65816.md section 14): Base, a root, and Other, a second root, each with its metaclass. The records are
; constant, in OBJC_CLASS (every class record of a program in one bank), each class listed in ld65's table of classes
; (.CONDES type 5); their method lists and names in OBJC_CONST, in any bank; their selectors ld65's (SELECTORS); each
; class's state in DATA, shared with its metaclass. Two protocols (oocc#183), in OBJC_CONST: Root, with an instance
; method, and Adding, which adopts Root, with a method, a class method and an optional one of each; Base adopts Adding,
; Other Root; Other has a doesNotRecognizeSelector: of its own (oocc#184). Base has a +load (its metaclass's method
; list), Other none; Late, a category of Other, has one. Each module that writes records imports the runtime's
; __objc_abi_2, so that one written for another layout fails to link. And what C can't write: each class's and
; protocol's far address, for main.c, and the names with the prototypes main.c calls the _stk entry by. subclass.s has
; Sub, Plain and a category of Base.

        .setcpu "65816"
        .a16
        .i16
        .export _BaseMeta, _OtherMeta, _BaseClass, _OtherClass, _send_point, _send_sum
        .export _Root, _RootProtocol, _AddingProtocol
        .forceimport __objc_abi_2       ; the records' layout: spec/abi-65816.md section 14
        .condes _Base, 5
        .condes _Other, 5
        .condes _Other_Late, 6
        .import _late_load
        .import _base_add, _base_kind, _base_sum, _base_point, _base_initialize, _base_count, _base_load
        .import _other_add, _other_initialize, _other_dnr, __sel_doesNotRecognizeSelector_C
        .import __sel_add_C, __sel_kind_C, __sel_sum_C, __sel_point_C, __sel_initialize, __sel_count_C, __sel_load
        .import __sel_version_C
        .import __objc_msgSend_stk

; A 4-byte far pointer
.macro  far     addr
        .faraddr addr
        .byte   0
.endmacro

; A class record (30 bytes): isa, super_class, name, methods, method_count, instance_size, state, protocols,
; protocol_count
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

; A protocol (42 bytes): isa (0), name, the protocols it adopts and their count, its selectors and their count:
; required instance methods, required class methods, optional instance methods, optional class methods; then the
; record's size and its flags (none yet)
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

; A method list's entry: the selector, the method
.macro  method  sel, imp
        .word   sel
        far     imp
.endmacro

; A class's state (10 bytes): its flags, the class, the head of its categories (linked before main())
.macro  state   cls
        .word   0
        far     cls
        far     0
.endmacro

        .segment "OBJC_CLASS"

_BaseMeta:
        class   _BaseMeta, 0, basename, basecm, 3, 0, basestate, 0, 0
_Base:  class   _BaseMeta, 0, basename, baseim, 4, 4, basestate, baseprotos, 1
_OtherMeta:
        class   _OtherMeta, 0, othername, othercm, 1, 0, otherstate, 0, 0
_Other: class   _OtherMeta, 0, othername, otherim, 2, 4, otherstate, otherprotos, 1

        .segment "OBJC_CONST"

basecm: method  __sel_initialize, _base_initialize
        method  __sel_count_C, _base_count
        method  __sel_load, _base_load
baseim: method  __sel_add_C, _base_add
        method  __sel_kind_C, _base_kind
        method  __sel_sum_C, _base_sum
        method  __sel_point_C, _base_point
othercm:
        method  __sel_initialize, _other_initialize
otherim:
        method  __sel_add_C, _other_add
        method  __sel_doesNotRecognizeSelector_C, _other_dnr

basename:
        .asciiz "Base"
othername:
        .asciiz "Other"

; The protocols each class adopts
baseprotos:
        far     _Adding
otherprotos:
        far     _Root

; Root: kind:
_Root:  protocol rootname, 0, 0, rootm, 1, 0, 0, 0, 0, 0, 0
rootm:  .word   __sel_kind_C
rootname:
        .asciiz "Root"

; Adding <Root>: add:, +count:; optional sum:, +version:
_Adding:
        protocol addingname, addingprotos, 1, addingm, 1, addingcm, 1, addingom, 1, addingocm, 1
addingprotos:
        far     _Root
addingm:
        .word   __sel_add_C
addingcm:
        .word   __sel_count_C
addingom:
        .word   __sel_sum_C
addingocm:
        .word   __sel_version_C
addingname:
        .asciiz "Adding"

; Late, a category of Other: a +load and nothing else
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

_Other_Late:
        category _Other, latename, 0, 0, latecm, 1, latestate, 0, 0
latecm: method  __sel_load, _late_load
latename:
        .asciiz "Late"

        .segment "DATA"

basestate:
        state   _Base
otherstate:
        state   _Other

        .segment "BSS"

latestate:
        .res    4               ; the next category of Other

        .segment "RODATA"

; const Class BaseClass, OtherClass
_BaseClass:
        far     _Base
_OtherClass:
        far     _Other

; const Proto RootProtocol, AddingProtocol
_RootProtocol:
        far     _Root
_AddingProtocol:
        far     _Adding

        .segment "CODE"

; struct pt send_point (id self, SEL sel, int k), int send_sum (id self, SEL sel, int n, ...): sends by the _stk
; entry, a struct result and a variadic method
_send_point:
_send_sum:
        jml     __objc_msgSend_stk

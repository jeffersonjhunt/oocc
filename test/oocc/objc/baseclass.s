; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; What base.m's classes need that the front end doesn't write yet (spec/abi-65816.md section 14): Base and Other are
; base.m's, their records the front end's (oocc#186). Two protocols (oocc#183), in OBJC_CONST, until step F writes
; them: Root, with an instance method, and Adding, which adopts Root, with a method, a class method and an optional
; one of each; Base adopts Adding, Other Root, each record named as the front end names a protocol's. Late, a
; category of Other (which has no +load) with a +load, listed in ld65's table of categories (.CONDES type 6). Each
; module that writes records imports the runtime's __objc_abi_2, so that one written for another layout fails to link.
; And what C can't write: each class's and protocol's far address, for main.c, and the names with the prototypes
; main.c calls the _stk entry by (step E's). subclass.s has a category of Base.

        .setcpu "65816"
        .a16
        .i16
        .export _BaseClass, _OtherClass, _send_point, _send_sum
        .export __OBJC_PROTOCOL_Root, __OBJC_PROTOCOL_Adding, _RootProtocol, _AddingProtocol
        .forceimport __objc_abi_2       ; the records' layout: spec/abi-65816.md section 14
        .condes _Other_Late, 6
        .import __OBJC_CLASS_Base, __OBJC_CLASS_Other
        .import _late_load
        .import __sel_add_C, __sel_kind_C, __sel_sum_C, __sel_count_C, __sel_load, __sel_version_C
        .import __objc_msgSend_stk

; A 4-byte far pointer
.macro  far     addr
        .faraddr addr
        .byte   0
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

        .segment "OBJC_CONST"

; Root: kind:
__OBJC_PROTOCOL_Root:
        protocol rootname, 0, 0, rootm, 1, 0, 0, 0, 0, 0, 0
rootm:  .word   __sel_kind_C
rootname:
        .asciiz "Root"

; Adding <Root>: add:, +count:; optional sum:, +version:
__OBJC_PROTOCOL_Adding:
        protocol addingname, addingprotos, 1, addingm, 1, addingcm, 1, addingom, 1, addingocm, 1
addingprotos:
        far     __OBJC_PROTOCOL_Root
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
        category __OBJC_CLASS_Other, latename, 0, 0, latecm, 1, latestate, 0, 0
latecm: method  __sel_load, _late_load
latename:
        .asciiz "Late"

        .segment "BSS"

latestate:
        .res    4               ; the next category of Other

        .segment "RODATA"

; const Class BaseClass, OtherClass
_BaseClass:
        far     __OBJC_CLASS_Base
_OtherClass:
        far     __OBJC_CLASS_Other

; const Proto RootProtocol, AddingProtocol
_RootProtocol:
        far     __OBJC_PROTOCOL_Root
_AddingProtocol:
        far     __OBJC_PROTOCOL_Adding

        .segment "CODE"

; struct pt send_point (id self, SEL sel, int k), int send_sum (id self, SEL sel, int n, ...): sends by the _stk
; entry, a struct result and a variadic method
_send_point:
_send_sum:
        jml     __objc_msgSend_stk

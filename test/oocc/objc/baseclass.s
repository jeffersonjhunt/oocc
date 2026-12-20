; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; main.c's classes, as oocc's Objective-C front end is to write them (doc/design/objc-message-send.md section 4,
; spec/abi-65816.md section 14): Base, a root, and Other, a second root, each with its metaclass. The records are
; constant, in OBJC_CLASS (every class record of a program in one bank), each class listed in ld65's table of classes
; (.CONDES type 5); their method lists and names in OBJC_CONST, in any bank; their selectors ld65's (SELECTORS); each
; class's state in DATA, shared with its metaclass. And what C can't write: each class's far address, for main.c, and
; the names with the prototypes main.c calls the _stk entry by. subclass.s has Sub and a category of Base.

        .setcpu "65816"
        .a16
        .i16
        .export _BaseMeta, _OtherMeta, _BaseClass, _OtherClass, _send_point, _send_sum
        .condes _Base, 5
        .condes _Other, 5
        .import _base_add, _base_kind, _base_sum, _base_point, _base_initialize, _base_count
        .import _other_add, _other_initialize
        .import __sel_add_C, __sel_kind_C, __sel_sum_C, __sel_point_C, __sel_initialize, __sel_count_C
        .import __objc_msgSend_stk

; A 4-byte far pointer
.macro  far     addr
        .faraddr addr
        .byte   0
.endmacro

; A class record (24 bytes): isa, super_class, name, methods, method_count, instance_size, state
.macro  class   isa, super, name, methods, count, size, state
        far     isa
        far     super
        far     name
        far     methods
        .word   count, size
        far     state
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
        class   _BaseMeta, 0, basename, basecm, 2, 0, basestate
_Base:  class   _BaseMeta, 0, basename, baseim, 4, 4, basestate
_OtherMeta:
        class   _OtherMeta, 0, othername, othercm, 1, 0, otherstate
_Other: class   _OtherMeta, 0, othername, otherim, 1, 4, otherstate

        .segment "OBJC_CONST"

basecm: method  __sel_initialize, _base_initialize
        method  __sel_count_C, _base_count
baseim: method  __sel_add_C, _base_add
        method  __sel_kind_C, _base_kind
        method  __sel_sum_C, _base_sum
        method  __sel_point_C, _base_point
othercm:
        method  __sel_initialize, _other_initialize
otherim:
        method  __sel_add_C, _other_add

basename:
        .asciiz "Base"
othername:
        .asciiz "Other"

        .segment "DATA"

basestate:
        state   _Base
otherstate:
        state   _Other

        .segment "RODATA"

; const Class BaseClass, OtherClass
_BaseClass:
        far     _Base
_OtherClass:
        far     _Other

        .segment "CODE"

; struct pt send_point (id self, SEL sel, int k), int send_sum (id self, SEL sel, int n, ...): sends by the _stk
; entry, a struct result and a variadic method
_send_point:
_send_sum:
        jml     __objc_msgSend_stk

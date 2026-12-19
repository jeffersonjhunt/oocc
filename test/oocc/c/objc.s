; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; objc.c's classes, as oocc's Objective-C front end is to write them (doc/design/objc-message-send.md section 4):
; constant records, their selectors ld65's (the SELECTORS feature), the classes' state in DATA. Base, a root, and
; Sub, its subclass, each with its metaclass. And what C can't write: a super send (Y the class to search from)
; and names with the prototypes objc.c calls the _stk entry by.

        .setcpu "65816"
        .a16
        .i16
        .export _Base, _BaseMeta, _Sub, _SubMeta, _super_add, _super_point, _send_point, _send_sum
        .import _base_add, _base_kind, _base_sum, _base_point, _base_initialize, _base_count
        .import _sub_add, _sub_twice, _sub_point
        .import __sel_add_C, __sel_kind_C, __sel_sum_C, __sel_point_C, __sel_initialize, __sel_count_C
        .import __sel_twice_C
        .import __objc_msgSend_stk, __objc_msgSendSuper, __objc_msgSendSuper_stk

; A 4-byte far pointer
.macro  far     addr
        .faraddr addr
        .byte   0
.endmacro

; A class record: isa, super_class, name, methods, method_count, instance_size, state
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

        .segment "RODATA"

_BaseMeta:
        class   _BaseMeta, 0, basename, basecm, 2, 0, basestate
_Base:  class   _BaseMeta, 0, basename, baseim, 4, 4, basestate
_SubMeta:
        class   _BaseMeta, _BaseMeta, subname, 0, 0, 0, substate
_Sub:   class   _SubMeta, _Base, subname, subim, 3, 4, substate

basecm: method  __sel_initialize, _base_initialize
        method  __sel_count_C, _base_count
baseim: method  __sel_add_C, _base_add
        method  __sel_kind_C, _base_kind
        method  __sel_sum_C, _base_sum
        method  __sel_point_C, _base_point
subim:  method  __sel_add_C, _sub_add
        method  __sel_twice_C, _sub_twice
        method  __sel_point_C, _sub_point

basename:
        .asciiz "Base"
subname:
        .asciiz "Sub"

        .segment "DATA"

basestate:
        .word   0
        far     _Base
substate:
        .word   0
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

; struct pt send_point (id self, SEL sel, int k), int send_sum (id self, SEL sel, int n, ...): sends by the _stk
; entry, a struct result and a variadic method
_send_point:
_send_sum:
        jml     __objc_msgSend_stk

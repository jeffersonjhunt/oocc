; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc#186's expected data: the class records baseclass.s and subclass.s wrote by hand before the front end wrote
; them (spec/abi-65816.md section 14), kept for records.c to compare the front end's with, field by field. The same
; records, their labels prefixed old_, their methods the front end's names (base.m's and asub.m's), Sub named ASub;
; not listed in ld65's table of classes, so that the runtime never sees them. And the two lists records.c reads, in
; the same order: the front end's records, and these.

        .setcpu "65816"
        .a16
        .i16
        .export _records_new, _records_old
        .import __OBJC_META_Base, __OBJC_CLASS_Base, __OBJC_META_Other, __OBJC_CLASS_Other
        .import __OBJC_META_ASub, __OBJC_CLASS_ASub, __OBJC_META_Plain, __OBJC_CLASS_Plain
        .import __OBJC_PROTOCOL_Adding, __OBJC_PROTOCOL_Root
        .import __c_Base_initialize, __c_Base_count_C, __c_Base_load
        .import __i_Base_add_C, __i_Base_kind_C, __i_Base_sum_C, __i_Base_point_C
        .import __c_Other_initialize, __i_Other_add_C, __i_Other_doesNotRecognizeSelector_C
        .import __c_ASub_load, __c_ASub_twice_C, __i_ASub_add_C, __i_ASub_twice_C, __i_ASub_point_C
        .import __sel_add_C, __sel_kind_C, __sel_sum_C, __sel_point_C, __sel_initialize, __sel_count_C, __sel_load
        .import __sel_doesNotRecognizeSelector_C, __sel_twice_C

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

.macro  method  sel, imp
        .word   sel
        far     imp
.endmacro

.macro  state   cls
        .word   0
        far     cls
        far     0
.endmacro

        .segment "OBJC_CLASS"

old_BaseMeta:
        class   old_BaseMeta, 0, basename, basecm, 3, 0, basestate, 0, 0
old_Base:
        class   old_BaseMeta, 0, basename, baseim, 4, 4, basestate, baseprotos, 1
old_OtherMeta:
        class   old_OtherMeta, 0, othername, othercm, 1, 0, otherstate, 0, 0
old_Other:
        class   old_OtherMeta, 0, othername, otherim, 2, 4, otherstate, otherprotos, 1
old_SubMeta:
        class   old_BaseMeta, old_BaseMeta, subname, subcm, 2, 0, substate, 0, 0
old_Sub:
        class   old_SubMeta, old_Base, subname, subim, 3, 4, substate, 0, 0
old_PlainMeta:
        class   old_BaseMeta, old_BaseMeta, plainname, 0, 0, 0, plainstate, 0, 0
old_Plain:
        class   old_PlainMeta, old_Base, plainname, 0, 0, 4, plainstate, 0, 0

        .segment "OBJC_CONST"

basecm: method  __sel_initialize, __c_Base_initialize
        method  __sel_count_C, __c_Base_count_C
        method  __sel_load, __c_Base_load
baseim: method  __sel_add_C, __i_Base_add_C
        method  __sel_kind_C, __i_Base_kind_C
        method  __sel_sum_C, __i_Base_sum_C
        method  __sel_point_C, __i_Base_point_C
othercm:
        method  __sel_initialize, __c_Other_initialize
otherim:
        method  __sel_add_C, __i_Other_add_C
        method  __sel_doesNotRecognizeSelector_C, __i_Other_doesNotRecognizeSelector_C
subcm:  method  __sel_load, __c_ASub_load
        method  __sel_twice_C, __c_ASub_twice_C        ; oocc#117 (R243-8)
subim:  method  __sel_add_C, __i_ASub_add_C
        method  __sel_twice_C, __i_ASub_twice_C
        method  __sel_point_C, __i_ASub_point_C

basename:
        .asciiz "Base"
othername:
        .asciiz "Other"
subname:
        .asciiz "ASub"
plainname:
        .asciiz "Plain"

baseprotos:
        far     __OBJC_PROTOCOL_Adding
otherprotos:
        far     __OBJC_PROTOCOL_Root

        .segment "DATA"

basestate:
        state   old_Base
otherstate:
        state   old_Other
substate:
        state   old_Sub
plainstate:
        state   old_Plain

        .segment "RODATA"

; const Class records_new[8], records_old[8]: each class's metaclass, then the class
_records_new:
        far     __OBJC_META_Base
        far     __OBJC_CLASS_Base
        far     __OBJC_META_Other
        far     __OBJC_CLASS_Other
        far     __OBJC_META_ASub
        far     __OBJC_CLASS_ASub
        far     __OBJC_META_Plain
        far     __OBJC_CLASS_Plain
_records_old:
        far     old_BaseMeta
        far     old_Base
        far     old_OtherMeta
        far     old_Other
        far     old_SubMeta
        far     old_Sub
        far     old_PlainMeta
        far     old_Plain

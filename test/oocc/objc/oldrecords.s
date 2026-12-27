; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc#186's expected data: the class records baseclass.s and subclass.s wrote by hand before the front end wrote
; them (spec/abi-65816.md section 14), kept for records.c to compare the front end's with, field by field. The same
; records, their labels prefixed old_, their methods the front end's names (base.m's and asub.m's), Sub named ASub;
; not listed in ld65's table of classes, so that the runtime never sees them. And the two lists records.c reads, in
; the same order: the front end's records, and these. oocc#187: Other's kind:, Root's, which base.m defines now; and
; the category and protocol records baseclass.s and subclass.s wrote by hand before the front end wrote them (Root,
; Adding and Tripling; Late, of Other, and Extra, of Base), the same way, the categories not listed in ld65's table of
; categories; and the two lists of categories records.c reads, the front end's and these.

        .setcpu "65816"
        .a16
        .i16
        .export _records_new, _records_old, _categories_new, _categories_old
        .import __OBJC_META_Base, __OBJC_CLASS_Base, __OBJC_META_Other, __OBJC_CLASS_Other
        .import __OBJC_META_ASub, __OBJC_CLASS_ASub, __OBJC_META_Plain, __OBJC_CLASS_Plain
        .import __OBJC_CATEGORY_Base_Extra, __OBJC_CATEGORY_Other_Late
        .import __c_Base_initialize, __c_Base_count_C, __c_Base_load
        .import __i_Base_add_C, __i_Base_kind_C, __i_Base_sum_C, __i_Base_point_C
        .import __c_Other_initialize, __i_Other_add_C, __i_Other_doesNotRecognizeSelector_C, __i_Other_kind_C
        .import __i_Base_Extra_kind_C, __i_Base_Extra_triple_C, __c_Base_Extra_version_C, __c_Base_Extra_load
        .import __c_Other_Late_load
        .import __c_ASub_load, __c_ASub_twice_C, __i_ASub_add_C, __i_ASub_twice_C, __i_ASub_point_C
        .import __sel_add_C, __sel_kind_C, __sel_sum_C, __sel_point_C, __sel_initialize, __sel_count_C, __sel_load
        .import __sel_doesNotRecognizeSelector_C, __sel_twice_C, __sel_triple_C, __sel_version_C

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

old_BaseMeta:
        class   old_BaseMeta, old_Base, basename, basecm, 3, 0, basestate, 0, 0
old_Base:
        class   old_BaseMeta, 0, basename, baseim, 4, 4, basestate, baseprotos, 1
old_OtherMeta:
        class   old_OtherMeta, old_Other, othername, othercm, 1, 0, otherstate, 0, 0
old_Other:
        class   old_OtherMeta, 0, othername, otherim, 3, 4, otherstate, otherprotos, 1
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
        method  __sel_kind_C, __i_Other_kind_C          ; oocc#187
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
        far     old_Adding
otherprotos:
        far     old_Root

; Root: kind:
old_Root:
        protocol rootname, 0, 0, rootm, 1, 0, 0, 0, 0, 0, 0
rootm:  .word   __sel_kind_C
rootname:
        .asciiz "Root"

; Adding <Root>: add:, +count:; optional sum:, +version:
old_Adding:
        protocol addingname, addingprotos, 1, addingm, 1, addingcm, 1, addingom, 1, addingocm, 1
addingprotos:
        far     old_Root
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

; Tripling: triple:
old_Tripling:
        protocol triplingname, 0, 0, triplingm, 1, 0, 0, 0, 0, 0, 0
triplingm:
        .word   __sel_triple_C
triplingname:
        .asciiz "Tripling"

; Extra, a category of Base: kind: and triple:, +version: and +load; Tripling and Root
old_Base_Extra:
        category old_Base, extraname, extraim, 2, extracm, 2, extrastate, extraprotos, 2
extraim:
        method  __sel_kind_C, __i_Base_Extra_kind_C
        method  __sel_triple_C, __i_Base_Extra_triple_C
extracm:
        method  __sel_version_C, __c_Base_Extra_version_C
        method  __sel_load, __c_Base_Extra_load
extraprotos:
        far     old_Tripling
        far     old_Root
extraname:
        .asciiz "Extra"

; Late, a category of Other: a +load and nothing else
old_Other_Late:
        category old_Other, latename, 0, 0, latecm, 1, latestate, 0, 0
latecm: method  __sel_load, __c_Other_Late_load
latename:
        .asciiz "Late"

        .segment "DATA"

basestate:
        state   old_Base
otherstate:
        state   old_Other
substate:
        state   old_Sub
plainstate:
        state   old_Plain

        .segment "BSS"

extrastate:
        .res    4               ; the next category of Base
latestate:
        .res    4               ; the next category of Other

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

; const Category categories_new[2], categories_old[2] (oocc#187)
_categories_new:
        far     __OBJC_CATEGORY_Base_Extra
        far     __OBJC_CATEGORY_Other_Late
_categories_old:
        far     old_Base_Extra
        far     old_Other_Late

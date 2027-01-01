; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc#293, muldiv_matches_soft (ops.c): each runtime helper called as the compiler's code calls it (libsrc/rt816.s,
; rt816ll.s), on ha and hb (16 bits), la and lb (32) and qa and qb (64), its result in hr, lr or qr: the soft ones,
; or lib/muldiv.lib's unit ones in a -muldiv link. The variables are reached through DBR, C's data bank in either
; model.

        .setcpu "65816"
        .a16
        .i16
        .export _ha, _hb, _hr, _la, _lb, _lr, _qa, _qb, _qr
        .export _h_mul16, _h_udiv16, _h_umod16, _h_sdiv16, _h_smod16
        .export _h_mul32, _h_udiv32, _h_umod32, _h_sdiv32, _h_smod32
        .export _h_mul64, _h_udiv64, _h_umod64, _h_sdiv64, _h_smod64
        .import n816_mul16, n816_udiv16, n816_umod16, n816_sdiv16, n816_smod16
        .import n816_mul32, n816_udiv32, n816_umod32, n816_sdiv32, n816_smod32
        .import n816_mul64, n816_udiv64, n816_umod64, n816_sdiv64, n816_smod64

r0      = $00
r1      = $04
rq      = $22

.macro  H16     name, helper
name:   lda     a:_hb
        sta     r0
        lda     a:_ha
        jsl     f:helper
        sta     a:_hr
        rtl
.endmacro

.macro  H32     name, helper
name:   lda     a:_lb
        sta     r0
        lda     a:_lb+2
        sta     r0+2
        lda     a:_la
        ldx     a:_la+2
        jsl     f:helper
        sta     a:_lr
        stx     a:_lr+2
        rtl
.endmacro

.macro  H64     name, helper
        .local  in, out
name:   ldx     #0
in:     lda     a:_qa,x
        sta     r0,x
        lda     a:_qb,x
        sta     rq,x
        inx
        inx
        cpx     #8
        bne     in
        jsl     f:helper
        ldx     #0
out:    lda     rq,x
        sta     a:_qr,x
        inx
        inx
        cpx     #8
        bne     out
        rtl
.endmacro

        .code
        H16     _h_mul16, n816_mul16
        H16     _h_udiv16, n816_udiv16
        H16     _h_umod16, n816_umod16
        H16     _h_sdiv16, n816_sdiv16
        H16     _h_smod16, n816_smod16
        H32     _h_mul32, n816_mul32
        H32     _h_udiv32, n816_udiv32
        H32     _h_umod32, n816_umod32
        H32     _h_sdiv32, n816_sdiv32
        H32     _h_smod32, n816_smod32
        H64     _h_mul64, n816_mul64
        H64     _h_udiv64, n816_udiv64
        H64     _h_umod64, n816_umod64
        H64     _h_sdiv64, n816_sdiv64
        H64     _h_smod64, n816_smod64

        .bss
_ha:    .res    2
_hb:    .res    2
_hr:    .res    2
_la:    .res    4
_lb:    .res    4
_lr:    .res    4
_qa:    .res    8
_qb:    .res    8
_qr:    .res    8

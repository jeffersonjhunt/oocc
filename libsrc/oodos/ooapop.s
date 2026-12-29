; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc (oocc issue 140): <ooap.h>'s arithmetic and the transcendentals, the hot path, in assembly (ooap.c has the
; rest, and says how the library drives the card). Each is the register sequence ooap's test vectors give
; (contracts/vectors.md):
;
;   a binary operation  OPBUF = a, FLD (R0 = a); OPBUF = b, CMD (R0 = R0 op b); FST (OPBUF = R0)
;   a unary one         OPBUF = x, CMD (R0 = op x); FST
;
; each command followed by STATUS read until BUSY clears; ooap_errcode is the command's ERRCODE ORed with the FST's,
; and the result OPBUF's first 4 bytes, the library's format's. Called from C (spec/abi-65816.md, sections 1-6 and
; 9): the first argument in A (low word) and X, the second at 4,s; the result in A and X. The card's registers are at
; the 24-bit address __ooap_regs holds (ooap.c's, from AP_OPEN), reached by [r0],y; r0-r2 are scratch. A 16-bit
; access to the card is its two bytes, the lower first.

        .setcpu "65816"
        .a16
        .i16

        .export _ooap_add, _ooap_sub, _ooap_mul, _ooap_div
        .export _ooap_sqrt, _ooap_floor, _ooap_trunc
        .export _ooap_sin, _ooap_cos, _ooap_tan, _ooap_atan, _ooap_exp, _ooap_log
        .import ___ooap_regs, _ooap_errcode
        .import ___ooap_mtx, ___thrd_live, _mtx_lock, _mtx_unlock       ; (oocc#254) ooap.c's lock
        .forceimport __oocc_model_large ; the large data model's: DBR is the data bank, where the two variables are

OOAP = 0                                ; the registers' offsets in the card's block
        .include "ooap/ooap.inc"

r0      = $00                           ; the card's registers, 24 bits
r1      = $04                           ; the operand
CMDB    = $08                           ; the command
ERRB    = $09                           ; the command's ERRCODE

        .segment "LIBCODE"

_ooap_add:
        ldy     #OOAP_C_FADD
        bra     op2
_ooap_sub:
        ldy     #OOAP_C_FSUB
        bra     op2
_ooap_mul:
        ldy     #OOAP_C_FMUL
        bra     op2
_ooap_div:
        ldy     #OOAP_C_FDIV
        bra     op2
_ooap_sqrt:
        ldy     #OOAP_C_FSQRT
        bra     op1
_ooap_floor:
        ldy     #OOAP_C_FINT
        bra     op1
_ooap_trunc:
        ldy     #OOAP_C_FTRUNC
        bra     op1
_ooap_sin:
        ldy     #OOAP_C_FSIN
        bra     op1
_ooap_cos:
        ldy     #OOAP_C_FCOS
        bra     op1
_ooap_tan:
        ldy     #OOAP_C_FTAN
        bra     op1
_ooap_atan:
        ldy     #OOAP_C_FATAN
        bra     op1
_ooap_exp:
        ldy     #OOAP_C_FEXP
        bra     op1
_ooap_log:
        ldy     #OOAP_C_FLN
        bra     op1

; A and X a, 4,s b, Y the command
op2:    jsr     lock
        sty     CMDB
        sta     r1
        stx     r1 + 2
        lda     a:___ooap_regs
        sta     r0
        lda     a:___ooap_regs + 2
        sta     r0 + 2
        lda     r1                      ; OPBUF = a
        ldy     #OOAP_OPBUF
        sta     [r0],y
        lda     r1 + 2
        ldy     #OOAP_OPBUF + 2
        sta     [r0],y
        sep     #$20
        .a8
        lda     #OOAP_C_FLD             ; R0 = a
        ldy     #OOAP_CMD
        sta     [r0],y
        ldy     #OOAP_STATUS
@busy:  lda     [r0],y
        bmi     @busy
        rep     #$20
        .a16
        lda     4,s                     ; then b, as op1's x
        sta     r1
        lda     6,s
        sta     r1 + 2
        bra     run

; A and X x, Y the command
op1:    jsr     lock
        sty     CMDB
        sta     r1
        stx     r1 + 2
        lda     a:___ooap_regs
        sta     r0
        lda     a:___ooap_regs + 2
        sta     r0 + 2

; OPBUF = r1, the command, FST: ERRCODE's, and OPBUF's 4 bytes in A and X
run:    lda     r1
        ldy     #OOAP_OPBUF
        sta     [r0],y
        lda     r1 + 2
        ldy     #OOAP_OPBUF + 2
        sta     [r0],y
        sep     #$20
        .a8
        lda     CMDB
        ldy     #OOAP_CMD
        sta     [r0],y
        ldy     #OOAP_STATUS
@busy1: lda     [r0],y
        bmi     @busy1
        ldy     #OOAP_ERRCODE
        lda     [r0],y
        sta     ERRB
        lda     #OOAP_C_FST
        ldy     #OOAP_CMD
        sta     [r0],y
        ldy     #OOAP_STATUS
@busy2: lda     [r0],y
        bmi     @busy2
        ldy     #OOAP_ERRCODE
        lda     [r0],y
        ora     ERRB
        sta     a:_ooap_errcode
        rep     #$20
        .a16
        ldy     #OOAP_OPBUF + 2
        lda     [r0],y
        tax
        ldy     #OOAP_OPBUF
        lda     [r0],y
        sep     #$20            ; (oocc#254) the card's lock dropped, if it was taken
        .a8
        pha
        lda     a:___thrd_live
        beq     @free
        pla
        rep     #$20
        .a16
        pha
        phx
        lda     #.loword(___ooap_mtx)
        ldx     #.bankbyte(___ooap_mtx)
        jsl     f:_mtx_unlock
        plx
        pla
        rtl
@free:  .a8
        pla
        rep     #$20
        .a16
        rtl

; (oocc#254) ooap.c's lock on the card, once a second thread has existed (__thrd_live); A, X and Y kept, and the
; stack as it was (op2's second argument is still at 4,s after the RTS)
lock:   pha
        sep     #$20
        .a8
        lda     a:___thrd_live
        rep     #$20
        .a16
        beq     @none
        phx
        phy
        lda     #.loword(___ooap_mtx)
        ldx     #.bankbyte(___ooap_mtx)
        jsl     f:_mtx_lock
        ply
        plx
@none:  pla
        rts

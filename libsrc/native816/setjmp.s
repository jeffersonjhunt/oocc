; oocc: setjmp() and longjmp() for the native 65816 back end (spec/abi-65816.md): the first argument in A, a
; second one stacked at 4,s above the 3-byte return address. Data is in bank 0 (DBR = 0), so a jmp_buf is
; reached through X.
;
; jmp_buf (include/native816/setjmp.h): [0] S at the call, the return address below it; [1] the return
; address's low 16 bits; [2] its bank; [3] D.
;
; C4(c): assembled with __OOCC_LARGE__ defined, the large data model's (spec/abi-65816.md section 9): buf is a
; 24-bit pointer in A (low word) and X (bank), retval at 4,s, and the jmp_buf is reached by [r0],y, in any bank.
; DBR is the data bank at both calls, so it isn't kept.

        .setcpu "65816"
        .a16
        .i16

        .export ___setjmp, _longjmp
.ifdef __OOCC_LARGE__
        .forceimport __oocc_model_large  ; 24-bit pointers: the large model's (spec/abi-65816.md 9.1)
.else
        .forceimport __oocc_model_small  ; bank-0 pointers: the small model's (spec/abi-65816.md 9.1)
.endif

        .segment "LIBCODE"     ; the library's code: bank 2 (native.cfg)

.ifdef __OOCC_LARGE__
r0      = $00                   ; scratch, through D

; int setjmp (jmp_buf buf)
___setjmp:
        sta     r0              ; buf
        stx     r0+2
        tsc
        sta     [r0]            ; S at the call: 1,s-3,s are the return address
        ldy     #2
        lda     1,s
        sta     [r0],y
        ldy     #4
        lda     3,s
        and     #$00FF          ; the bank, without the byte above it
        sta     [r0],y
        ldy     #6
        tdc
        sta     [r0],y
        lda     #0              ; returning directly
        rtl

; void longjmp (jmp_buf buf, int retval): everything is read from buf before D changes, as r0 is reached through D
_longjmp:
        sta     r0              ; buf
        stx     r0+2
        lda     4,s             ; retval, or 1 for 0
        bne     :+
        inc     a
:       tax                     ; X = what setjmp returns
        lda     [r0]
        tcs                     ; S as at setjmp's call; the return address goes back below it
        ldy     #2
        lda     [r0],y
        sta     1,s
        sep     #$20
        .a8
        ldy     #4
        lda     [r0],y
        sta     3,s
        rep     #$20
        .a16
        ldy     #6
        lda     [r0],y
        tcd                     ; D last: r0 is the old D's
        txa                     ; setjmp returns retval
        rtl
.else

; int setjmp (jmp_buf buf)
___setjmp:
        tax                     ; X = buf
        tsc
        sta     a:0,x           ; S at the call: 1,s-3,s are the return address
        lda     1,s
        sta     a:2,x
        lda     3,s
        and     #$00FF          ; the bank, without the byte above it
        sta     a:4,x
        tdc
        sta     a:6,x
        lda     #0              ; returning directly
        rtl

; void longjmp (jmp_buf buf, int retval)
_longjmp:
        tax                     ; X = buf
        lda     4,s             ; retval, or 1 for 0
        bne     :+
        inc     a
:       tay
        lda     a:6,x
        tcd
        lda     a:0,x
        tcs                     ; S as at setjmp's call; the return address goes back below it
        lda     a:2,x
        sta     1,s
        sep     #$20
        .a8
        lda     a:4,x
        sta     3,s
        rep     #$20
        .a16
        tya                     ; setjmp returns retval
        rtl
.endif

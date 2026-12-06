; oocc: setjmp() and longjmp() for the native 65816 back end (spec/abi-65816.md): the first argument in A, a
; second one stacked at 4,s above the 3-byte return address. Data is in bank 0 (DBR = 0), so a jmp_buf is
; reached through X.
;
; jmp_buf (include/native816/setjmp.h): [0] S at the call, the return address below it; [1] the return
; address's low 16 bits; [2] its bank; [3] D.

        .setcpu "65816"
        .a16
        .i16

        .export ___setjmp, _longjmp
        .forceimport __oocc_model_small  ; bank-0 pointers: the small model's (spec/abi-65816.md 9.1)

        .segment "LIBCODE"     ; the library's code: bank 2 (native.cfg)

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

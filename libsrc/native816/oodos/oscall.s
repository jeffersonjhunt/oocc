; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc C6(a): OODOS 2.x's system call from C (include/native816/oodos.h; the OODOS 2.x Programmer's Guide, chapter
; 1): the one place the library calls OODOS.
;
; unsigned oodos_call(unsigned fn, unsigned long arg), and oodos_callp(unsigned fn, const void* arg), the same call:
; fn in A, arg at 4,s (its low word) and 6,s (its bank, and a 0), by spec/abi-65816.md sections 3 and 9.6. OS_CALL
; takes the function in X, the argument's low 16 bits in A and a pointer's bank in Y, and gives back carry clear for
; done or set for not, with the result or the error in A, and a 32-bit result's high word in X. It keeps D, the data
; bank and the stack, so oodos_a and oodos_x are written through DBR, the data bank C runs with (9.3). The result
; is 0 for done, else the error, never 0 (chapter 1: 0 is never an error).

        .setcpu "65816"
        .a16
        .i16

        .export _oodos_call, _oodos_callp
        .export _oodos_a, _oodos_x
        .forceimport __oocc_model_large ; the large data model's (spec/abi-65816.md 9.1): DBR is the data bank

OS_CALL = $00F800

        .segment "LIBCODE"

_oodos_call:
_oodos_callp:
        tax                     ; the function
        lda     6,s             ; the argument's bank (its byte 3 is 0 for a pointer)
        tay
        lda     4,s             ; its low 16 bits
        jsl     f:OS_CALL
        sta     a:_oodos_a      ; neither store changes the carry
        stx     a:_oodos_x
        bcs     failed
        lda     #0              ; done
failed: rtl                     ; not done: A is the error

        .bss
_oodos_a:
        .res    2
_oodos_x:
        .res    2

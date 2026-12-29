; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc C6(a): OODOS 2.x's system call from C (include/oodos.h; the OODOS 2.x Programmer's Guide, chapter
; 1): the one place the library calls OODOS.
;
; unsigned oodos_call(unsigned fn, unsigned long arg), and oodos_callp(unsigned fn, const void* arg), the same call:
; fn in A, arg at 4,s (its low word) and 6,s (its bank, and a 0), by spec/abi-65816.md sections 3 and 9.6. OS_CALL
; takes the function in X, the argument's low 16 bits in A and a pointer's bank in Y, and gives back carry clear for
; done or set for not, with the result or the error in A, and a 32-bit result's high word in X. It keeps D, the data
; bank and the stack, so oodos_a and oodos_x are written through DBR, the data bank C runs with (9.3). The result
; is 0 for done, else the error, never 0 (chapter 1: 0 is never an error).

; oocc#254 (threads, the convention's next version: spec/abi-65816.md section 5): the results are each thread's,
; kept in its direct page, A at $2A and X at $2C, and __oodos_a() and __oodos_x() read the caller's (<oodos.h>'s
; oodos_a and oodos_x are macros over them). The BSS words _oodos_a and _oodos_x, which objects built before read by
; symbol, are still written, but only by the main thread's calls (D the main thread's, as crt0 kept it in
; __oodos_maind): so a worker's call never changes them between a main-thread call and an old object's read.

        .setcpu "65816"
        .a16
        .i16

        .export _oodos_call, _oodos_callp
        .export _oodos_a, _oodos_x
        .export ___oodos_a, ___oodos_x
        .import ___oodos_maind
        .forceimport __oocc_model_large ; the large data model's (spec/abi-65816.md 9.1): DBR is the data bank

OS_CALL = $00F800
DP_A    = $2A                   ; the thread's results (spec/abi-65816.md section 5)
DP_X    = $2C

        .segment "LIBCODE"

_oodos_call:
_oodos_callp:
        tax                     ; the function
        lda     6,s             ; the argument's bank (its byte 3 is 0 for a pointer)
        tay
        lda     4,s             ; its low 16 bits
        jsl     f:OS_CALL
        php                     ; the carry, done or not, kept across the compare
        sta     z:DP_A          ; the thread's own
        stx     z:DP_X
        tay
        tdc
        cmp     a:___oodos_maind
        bne     worker
        tya
        sta     a:_oodos_a      ; the main thread's: the BSS words too
        stx     a:_oodos_x
worker: tya
        plp
        bcs     failed
        lda     #0              ; done
failed: rtl                     ; not done: A is the error

; unsigned __oodos_a(void), unsigned __oodos_x(void): the calling thread's last results
___oodos_a:
        lda     z:DP_A
        rtl
___oodos_x:
        lda     z:DP_X
        rtl

        .bss
_oodos_a:
        .res    2
_oodos_x:
        .res    2

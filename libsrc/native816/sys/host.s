; oocc C1(e2): the native library's one way to the host: a request handed to run816 through its mailbox at
; $0F:FF00 (spec/run816-hostio.md). C's pointers reach only bank 0, so sys.c builds the request there and this
; copies it across, sets go last, spins until run816 clears it, and copies the result and the error back.
;
; long _oocc_host(struct _oocc_req* req): req in A (bank 0, spec/abi-65816.md section 3); the result in A (low
; word) and X (high word), and in req. X and Y are scratch (section 2); r0 is a scratch direct-page word.

        .p816
        .smart  off
        .a16
        .i16

        .export __oocc_host
        .forceimport __oocc_model_small  ; bank-0 pointers: the small model's (spec/abi-65816.md 9.1)

MBOX    = $0FFF00               ; go, then the request's fields, as in sys/oocc_sys.h's struct _oocc_req
RESULT  = 16                    ; the offset of result: what run816 writes, with err after it
REQSIZE = 22
r0      = $00

        .segment "LIBCODE"

__oocc_host:
        sta     r0              ; req
        sep     #$20
        .a8
        ldy     #1              ; op to off: everything before result, go aside
@out:   lda     (r0),y
        tyx
        sta     f:MBOX,x
        iny
        cpy     #RESULT
        bne     @out
        lda     #1
        sta     f:MBOX          ; go, last: run816 serves the request between run slices
@wait:  lda     f:MBOX
        bne     @wait
        ldy     #RESULT         ; result and err back
@in:    tyx
        lda     f:MBOX,x
        sta     (r0),y
        iny
        cpy     #REQSIZE
        bne     @in
        rep     #$20
        .a16
        ldy     #RESULT+2
        lda     (r0),y
        tax                     ; the high word
        ldy     #RESULT
        lda     (r0),y          ; the low word
        rtl

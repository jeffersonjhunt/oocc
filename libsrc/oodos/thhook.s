; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc#254 and oocc#264: the library's lock points (_OOCLIB_LOCK and _OOCLIB_UNLOCK, the heap's and the OO-AP's)
; test crt0's __thrd_live in line, and only once it is set (a second thread has existed) call __thrd_take and
; __thrd_drop here, which go on to what __thrd_lock or __thrd_unlock points at. thrd_create points those at mtx_lock
; and mtx_unlock, so only thrd_create links the locks' code (mtx.o and what it uses): a program that starts no thread
; links none of it, and pays a load and a branch at each lock point, not a call. The test here as well keeps an
; object built before oocc#264, whose lock points call here at once, as it was.
;
; void __thrd_take(mtx_t *mtx), void __thrd_drop(mtx_t *mtx): mtx in A (its address) and X (its bank), by the large
; model (9.6), and so to the function pointed at, which returns to the caller. DBR is the data bank, where the
; pointers and __thrd_live are. int (*__thrd_lock)(mtx_t *), (*__thrd_unlock)(mtx_t *): a far pointer's 4 bytes.

        .setcpu "65816"
        .a16
        .i16

        .export ___thrd_take, ___thrd_drop, ___thrd_lock, ___thrd_unlock
        .import ___thrd_live
        .forceimport __oocc_model_large

r0      = $00

        .segment "DATA"

___thrd_lock:   .faraddr nothing
                .byte   0
___thrd_unlock: .faraddr nothing
                .byte   0

        .segment "LIBCODE"

___thrd_take:
        ldy     #0
        bra     go
___thrd_drop:
        ldy     #4
go:     sta     z:r0                    ; the mtx's address, kept (r0 is scratch across a call)
        sep     #$20
        .a8
        lda     a:___thrd_live
        beq     none
        lda     a:___thrd_lock + 2,y    ; an RTL to the function: its bank, then its address less 1
        pha
        rep     #$20
        .a16
        lda     a:___thrd_lock,y
        dec     a
        pha
        lda     z:r0
        rtl                             ; to the function, with A and X the mtx; it returns to the caller

none:   rep     #$20
        .a16
nothing:
        lda     #0                      ; as a function, int nothing(mtx_t *): 0, thrd_success
        rtl

; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc#254 and oocc#264: the library's lock points (_OOCLIB_LOCK and _OOCLIB_UNLOCK, the heap's and the OO-AP's) call
; __thrd_take and __thrd_drop here. Until the first thrd_create each is an RTL, so a lock point costs its call and
; nothing more. thrd_create, before its TH_START, points __thrd_lock and __thrd_unlock at mtx_lock and mtx_unlock and
; calls __thrd_arm, which writes over each RTL a JML to its function (never put back), so from then on every lock
; point goes on to the lock. Only thrd_create names mtx_lock and mtx_unlock, so only it links the locks' code (mtx.o
; and what it uses): a program that starts no thread links none of it. Nothing else runs while the JMLs are
; written: there is one thread until its TH_START.
;
; void __thrd_take(mtx_t *mtx), void __thrd_drop(mtx_t *mtx): mtx in A (its address) and X (its bank), by the large
; model (9.6), and so to the function jumped to, which returns to the caller. int (*__thrd_lock)(mtx_t *),
; (*__thrd_unlock)(mtx_t *): a far pointer's 4 bytes, in DATA. void __thrd_arm(void): DBR is the data bank.

        .setcpu "65816"
        .a16
        .i16

        .export ___thrd_take, ___thrd_drop, ___thrd_lock, ___thrd_unlock, ___thrd_arm
        .forceimport __oocc_model_large

OP_JML  = $5C                           ; JML long: the opcode, then the address's low, high and bank bytes

        .segment "DATA"

___thrd_lock:   .faraddr 0
                .byte   0
___thrd_unlock: .faraddr 0
                .byte   0

        .segment "LIBCODE"

___thrd_take:   rtl                     ; until __thrd_arm: JML mtx_lock
                .res    3
___thrd_drop:   rtl                     ; until __thrd_arm: JML mtx_unlock
                .res    3

___thrd_arm:
        lda     a:___thrd_lock          ; each JML's address first, its opcode last
        sta     f:___thrd_take + 1
        lda     a:___thrd_unlock
        sta     f:___thrd_drop + 1
        sep     #$20
        .a8
        lda     a:___thrd_lock + 2
        sta     f:___thrd_take + 3
        lda     a:___thrd_unlock + 2
        sta     f:___thrd_drop + 3
        lda     #OP_JML
        sta     f:___thrd_take
        sta     f:___thrd_drop
        rep     #$20
        .a16
        rtl

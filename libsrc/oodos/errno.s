; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc#254: errno for OODOS 2.x's programs, each thread's own, in oodos.lib in place of OOCLib's _OOCLIB/errno.c.
; <errno.h>'s errno is (*_OOCLIB_errno_func()), so objects built before call the same function and get the calling
; thread's: a pointer to D+$2E in bank 0 (spec/abi-65816.md section 5), which crt0 clears for the main thread and
; TH_START for a thread.
;
; int *_OOCLIB_errno_func(void): the pointer in A (its address) and X (its bank, 0), by the large model (9.6).

        .setcpu "65816"
        .a16
        .i16

        .export __OOCLIB_errno_func
        .forceimport __oocc_model_large

DP_ERRNO = $2E

        .segment "LIBCODE"

__OOCLIB_errno_func:
        tdc
        clc
        adc     #DP_ERRNO
        ldx     #0
        rtl

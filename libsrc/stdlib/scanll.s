; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc#216 (design D5): scanf's ll and j conversions, linked by the compiler's import. For a pointer to a long long passed to
; a variadic or unprototyped function the compiler writes ".forceimport __ooclib_scan_ll"; this module exports it as
; a constructor of the highest priority, 32 (D123-13), so the hook is set before any of C's constructors (7) runs,
; and links _OOCLIB_scan_ll, the conversions themselves. Model-free: the hook and the function are reached by long
; addressing only.
; Among priority 32, ld65 runs the constructors by name, the higher first (review R216-6): the hook is set before
; __objc_load (Objective-C's +load, priority 32 too) only because __ooclib_scan_ll sorts after __objc_load, so
; keep that order in a rename. A priority-32 constructor whose name sorts higher runs before the hook.

        .setcpu "65816"
        .a16
        .i16
        .constructor __ooclib_scan_ll, 32
        .import __OOCLIB_scan_ll, __OOCLIB_scan_ll_hook

        .segment "LIBCODE"

; The constructor: the hook is the function's far address, its bank in byte 2 and 0 in byte 3
__ooclib_scan_ll:
        lda     #.loword(__OOCLIB_scan_ll)
        sta     f:__OOCLIB_scan_ll_hook
        lda     #^__OOCLIB_scan_ll
        sta     f:__OOCLIB_scan_ll_hook+2
        rtl

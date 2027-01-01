; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc#293: -muldiv's start-up check, in lib/muldiv.lib, which rt816.s's unit module forces in: a constructor of the
; highest priority, 32 (spec/abi-65816.md section 13), so crt0 runs it before main() and before C's constructors (7).
; Among priority 32, ld65 runs the constructors by name, the higher first: __oomuldiv sorts above __ooclib_print_ll,
; __ooclib_scan_ll and __objc_load, so it runs before every other constructor of oocc's; keep that in a rename. On a
; chipset without the NorthBridge's multiply and divide unit (revision 6 or before: oocc_muldiv_check(), rt816.s's),
; it calls _oocc_muldiv_fail: the target library's (libsrc/muldiv/mdfail.c), which says so and ends the program; a
; freestanding library's, which runs no constructor, stops the CPU (libsrc/free/mdfail.s). Model-free.

        .setcpu "65816"
        .a16
        .i16
        .constructor __oomuldiv, 32
        .import _oocc_muldiv_check, __oocc_muldiv_fail

        .segment "LIBCODE"

__oomuldiv:
        jsl     f:_oocc_muldiv_check
        cmp     #$0000
        bne     @fail
        rtl
@fail:  jml     f:__oocc_muldiv_fail    ; no return

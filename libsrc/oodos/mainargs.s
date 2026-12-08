; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc: argv for OODOS 2.x programs whose main() takes parameters (the lean start, plans/lean-start.md). crt0.s's
; start calls __oocc_main. The compiler exports a main() without parameters as __oocc_main itself (src/cc65/
; codegen.c, g_mainnoargs), so this module isn't linked for it; a main() that takes parameters imports initmainargs
; (g_importmainargs) and doesn't export __oocc_main, so this module, the only one in oodos.lib that exports either,
; is linked for it, with the parser it calls (args.c). So is it for a main() the compiler didn't see, one in
; assembly for instance: it then gets argv whether it reads it or not.
;
; __oocc_main splits the command line into argv (args.c's _oocc_args) and calls main(argc, argv): argc in A, argv a
; 4-byte pointer to the list in the data bank (spec/abi-65816.md 9.7), and its result goes to exit().

        .setcpu "65816"
        .a16
        .i16

        .export __oocc_main, initmainargs
        .import _main, _exit
        .import __oocc_args, __oocc_argv        ; args.c

        .segment "LIBCODE"
__oocc_main:
initmainargs:
        jsl     f:__oocc_args   ; argc, in A
        pea     ^__oocc_argv    ; argv, stacked: its bank (and a 0)
        pea     .loword(__oocc_argv)
        jsl     f:_main
        jsl     f:_exit         ; exit(main's result): no return

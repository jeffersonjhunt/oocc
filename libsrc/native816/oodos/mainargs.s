; oocc: argv for OODOS 2.x programs whose main() takes parameters (the lean start, plans/lean-start.md). The compiler
; force-imports initmainargs for such a main (cc65's g_importmainargs, src/cc65/codegen.c), so this module, and the
; parser it calls (args.c), are linked only then. It is a constructor: oodos.cfg's CONDES puts it in
; __CONSTRUCTOR_TABLE__, which crt0.s's start calls by JSR (abs,X) from the code bank, before main. So it is in
; STARTUP, crt0's own segment and bank, and returns by RTS.
;
; It gives argc in A, and argv, the list _oocc_args filled in the data bank, as a 4-byte pointer in Y (its bank and a
; 0) and X (its address), for start to stack (spec/abi-65816.md 9.7).

        .setcpu "65816"
        .a16
        .i16

        .export initmainargs
        .constructor initmainargs
        .import __oocc_args, __oocc_argv        ; args.c

        .segment "STARTUP"
initmainargs:
        jsl     f:__oocc_args   ; argc, in A
        ldx     #.loword(__oocc_argv)
        ldy     #^__oocc_argv
        rts

; oocc C6(a): the startup code for OODOS 2.x programs (cl65 -t oodos; plans/c6-oodos-programs.md, part 2), the large
; data model's (spec/abi-65816.md section 9). OODOS's loader (the OODOS 2.x Programmer's Guide, chapters 2 and 6)
; has put the segments where it chose and made their relocations, loaded the data segment's bytes and zeroed the rest
; of it (BSS, its tail: lib/oodos.cfg), so nothing is copied or cleared here. It enters start with:
;   A, X and Y 16 bits, decimal clear, interrupts on;
;   A the process ID, kept in oodos_pid (include/native816/oodos.h);
;   X and Y the command line, a 24-bit pointer (X its address, Y its bank), kept in _oocc_cmdline for sys.c's
;     _oocc_args, which splits it into argv: argv[0] is "", spaces separate words, double quotes keep spaces in a
;     word and are removed, no escapes (oodos's hw/future/oocc-programs.md, its owner's answers 1 and 2);
;   D the program's own direct page (256 bytes unless the header asks), where C's pseudo-registers are (section 5);
;   S its stack (the header's: __STACKSIZE__), with a return address on it, which isn't used: the program ends by
;     OS_EXIT;
;   DBR the data segment's bank, the data bank C runs with (9.3).
; main(argc, argv) is called with argv a 4-byte pointer to the list in the data bank, and its result goes to exit(),
; which runs the atexit functions, flushes and closes the streams, and ends in _oocc_exit here: OS_EXIT with the
; status as the exit code.

        .setcpu "65816"
        .a16
        .i16

        .export __STARTUP__ : absolute = 1
        .export __oocc_model_large : absolute = 1       ; the large data model's (spec/abi-65816.md 9.1)
        .export start                   ; the entry: lib/oodos.cfg's FORMATS
        .export __oocc_exit             ; void _oocc_exit(int status), ../sys/oocc_sys.h
        .export _oodos_pid, __oocc_cmdline
        .import _main, _exit
        .import __oocc_args, __oocc_argv        ; sys.c

OS_CALL = $00F800
OS_EXIT = $0001

        .segment "STARTUP"
start:  sta     a:_oodos_pid    ; through DBR, the data bank
        stx     a:__oocc_cmdline
        tya
        and     #$00FF          ; the bank, and the pointer's byte 3, 0
        sta     a:__oocc_cmdline+2
        jsl     f:__oocc_args   ; argc, in A; argv in _oocc_argv
        pea     ^__oocc_argv    ; argv, stacked: its bank (and a 0)
        pea     .loword(__oocc_argv)
        jsl     f:_main
        jsl     f:_exit         ; exit(main's result): no return

; void _oocc_exit(int status): the end of the program, from exit(), abort() and _Exit(): OS_EXIT, with the status
; in A. It never comes back to a program (only OODOS's own call has an error); if it did, BRK ends the program.
__oocc_exit:
        ldx     #OS_EXIT
        jsl     f:OS_CALL
        brk     $00

        .bss
_oodos_pid:
        .res    2
__oocc_cmdline:
        .res    4

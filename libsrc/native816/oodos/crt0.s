; oocc C6(a): the startup code for OODOS 2.x programs (cl65 -t oodos; plans/c6-oodos-programs.md, part 2), the large
; data model's (spec/abi-65816.md section 9). OODOS's loader (the OODOS 2.x Programmer's Guide, chapters 2 and 6)
; has put the segments where it chose and made their relocations, loaded the data segment's bytes and zeroed the rest
; of it (BSS, its tail: lib/oodos.cfg), so nothing is copied or cleared here. It enters start with:
;   A, X and Y 16 bits, decimal clear, interrupts on;
;   A the process ID, kept in oodos_pid (include/native816/oodos.h);
;   X and Y the command line, a 24-bit pointer (X its address, Y its bank), kept in _oocc_cmdline for args.c's
;     _oocc_args, which splits it into argv: argv[0] is "", spaces separate words, double quotes keep spaces in a
;     word and are removed, no escapes (oodos's hw/future/oocc-programs.md, its owner's answers 1 and 2);
;   D the program's own direct page (256 bytes unless the header asks), where C's pseudo-registers are (section 5);
;   S its stack (the header's: __STACKSIZE__), with a return address on it, which isn't used: the program ends by
;     OS_EXIT;
;   DBR the data segment's bank, the data bank C runs with (9.3).
; It keeps the milliseconds at the start (TM_MS) in _oodos_ms0, for clock() (clock.c).
;
; The lean start (plans/lean-start.md): argv is set up only for a main() that takes parameters. The compiler then
; force-imports initmainargs (cc65's g_importmainargs), which mainargs.s exports as a constructor, so it and the
; parser (args.c) are linked only then, and oodos.cfg's CONDES puts it in __CONSTRUCTOR_TABLE__. start calls it if
; the table has it: it gives argc in A and argv, a 4-byte pointer to the list in the data bank, in Y (its bank) and
; X. Without it, main is called with argc 0 and argv a null pointer, which a main(void) doesn't read.
; main's result goes to exit(), which runs the atexit functions, flushes and closes the streams if any was opened
; or written (_Exit's hook), and ends in _oocc_exit here: OS_EXIT with the status as the exit code.

        .setcpu "65816"
        .a16
        .i16

        .export __STARTUP__ : absolute = 1
        .export __oocc_model_large : absolute = 1       ; the large data model's (spec/abi-65816.md 9.1)
        .export start                   ; the entry: lib/oodos.cfg's FORMATS
        .export __oocc_exit             ; void _oocc_exit(int status), ../sys/oocc_sys.h
        .export _oodos_pid, __oocc_cmdline
        .export __oodos_ms0             ; unsigned long _oodos_ms0, clock.c
        .import _main, _exit
        .import __CONSTRUCTOR_TABLE__, __CONSTRUCTOR_COUNT__    ; oodos.cfg's CONDES: initmainargs, if linked

OS_CALL = $00F800
OS_EXIT = $0001
TM_MS   = $1302

; initmainargs (mainargs.s) is the only constructor oodos.lib has: anything else in the table would be called as if
; it gave argc and argv
        .assert __CONSTRUCTOR_COUNT__ <= 1, lderror, "oodos.lib's crt0 calls one constructor, initmainargs"

        .segment "STARTUP"
start:  sta     a:_oodos_pid    ; through DBR, the data bank
        stx     a:__oocc_cmdline
        tya
        and     #$00FF          ; the bank, and the pointer's byte 3, 0
        sta     a:__oocc_cmdline+2
        ldx     #TM_MS          ; the milliseconds since the machine started, in X (high) and A (low)
        jsl     f:OS_CALL
        sta     a:__oodos_ms0
        stx     a:__oodos_ms0+2
        lda     #__CONSTRUCTOR_COUNT__
        beq     noargs          ; argc 0, in A
        ldx     #0
        jsr     (__CONSTRUCTOR_TABLE__,x)       ; initmainargs: argc in A, argv in Y (its bank) and X
        phy                     ; argv, stacked: its bank (and a 0)
        phx
        bra     call
noargs: pea     $0000           ; argv, a null pointer
        pea     $0000
call:   jsl     f:_main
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
__oodos_ms0:
        .res    4

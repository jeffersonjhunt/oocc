; oocc C2: the startup code for native 65816 images the OO-2's ROM monitor calls (plans/c2-oo2.md, answer 1), as
; oodos's stage S1 trial is run: the image is written at $010000 and called by the monitor's C command ("10000 C"),
; by JSL, in native mode with 8-bit registers. Its first bytes are fixed (oo2.cfg's HEAD):
;   $010000  JML start
;   $010004  _oo2_mark: an RTL alone, where a harness can stop and read A (oodos's test/s1/run816.cpp's markers)
;
; start keeps the monitor's P, DBR and D on the monitor's stack, moves to a stack of its own in bank 0, from
; STACK_TOP down, with the monitor's S on it; gives C its direct page at DPAGE and DBR 0 (spec/abi-65816.md);
; copies RODATA and DATA from the image to where they run in bank 0 and clears BSS (oo2.cfg); and calls main(0,
; argv) with argv a null pointer's list. main's result goes to exit(), which ends in _oocc_exit here: the monitor's
; S, D, DBR and P back, and RTL to the monitor with the status in A. The heap is from the end of BSS to the end of
; RAMHI.
;
; DPAGE and STACK_TOP are S1's ($3F00, and $7FFF down to $4000), so S1's harness measures them as it does vbcc's.

        .setcpu "65816"
        .a16
        .i16

        .export __STARTUP__ : absolute = 1
        .export __oocc_model_small : absolute = 1       ; the small data model's (spec/abi-65816.md 9.1)
        .export __oo2_mark              ; void _oo2_mark(unsigned id): an RTL at $010004
        .export __oocc_exit             ; void _oocc_exit(int status), ../sys/oocc_sys.h
        .export _oocc_heap_lo, _oocc_heap_hi    ; char* const, ../stdlib/heap.c
        .import _main, _exit
        .import __RAMHI_START__, __RAMHI_SIZE__
        .import __RODATA_LOAD__, __RODATA_RUN__, __RODATA_SIZE__
        .import __DATA_LOAD__, __DATA_RUN__, __DATA_SIZE__
        .import __BSS_RUN__, __BSS_SIZE__

; COPY seg: copy the segment's image to where it runs, by MVN (which sets DBR to the destination's bank, 0)
.macro  COPY    load, run, size
        .local  skip
        lda     #size
        beq     skip            ; MVN with A = $FFFF would copy 64 KB
        dec     a
        ldx     #.loword(load)
        ldy     #.loword(run)
        mvn     #^load, #^run
skip:
.endmacro

DPAGE     = $3F00               ; C's direct page: 64 bytes (section 5)
STACK_TOP = $7FFF               ; C's stack, down to $4000

        .segment "HEAD"
        jml     f:start
__oo2_mark:
        rtl

        .segment "STARTUP"
start:  php                     ; the monitor's P, DBR and D, on its stack
        rep     #$30
        .a16
        .i16
        phb
        phd
        tsc
        tax                     ; the monitor's S
        lda     #STACK_TOP
        tcs
        phx                     ; kept on C's stack, for _oocc_exit
        pea     DPAGE
        pld
        pea     $0000
        plb                     ; DBR = 0 (PLB pulls one byte; the second PLB the other)
        plb
        COPY    __RODATA_LOAD__, __RODATA_RUN__, __RODATA_SIZE__
        COPY    __DATA_LOAD__, __DATA_RUN__, __DATA_SIZE__
        ldx     #__BSS_SIZE__
        beq     bssdone
        sep     #$20
        .a8
clear:  stz     .loword(__BSS_RUN__-1),x
        dex
        bne     clear
        rep     #$20
        .a16
bssdone:
        tsc
        sta     exit_sp         ; where _oocc_exit unwinds to
        pea     noargs          ; argv: a list holding only its null pointer
        lda     #0              ; argc
        jsl     f:_main
        jsl     f:_exit         ; exit(main's result): no return

; void _oocc_exit(int status): the end of the program, from exit(), abort() and _Exit()
__oocc_exit:
        tay                     ; status
        lda     exit_sp
        tcs
        pla                     ; the monitor's S
        tcs
        tya
        pld
        plb
        plp                     ; the monitor's register widths, as it called
        rtl

        .rodata
noargs:
        .addr   0
_oocc_heap_lo:
        .addr   __BSS_RUN__ + __BSS_SIZE__
_oocc_heap_hi:
        .addr   __RAMHI_START__ + __RAMHI_SIZE__

        .bss
exit_sp:
        .res    2

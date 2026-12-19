; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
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
;
; C4(c): assembled with __OOCC_LARGE__ defined, the large data model's (spec/abi-65816.md section 9,
; lib/oo2-large.cfg): RODATA and DATA are copied into the data bank (DBANK, bank 4) and BSS cleared there, DBR is
; set to the data bank before any C runs; argv is a 4-byte pointer to a list of one 4-byte null pointer; the heap
; is a bank of its own (HEAP, bank 5), its bounds 4-byte pointers; and it exports __oocc_model_large (9.1).

        .setcpu "65816"
        .a16
        .i16

        .export __STARTUP__ : absolute = 1
        .export initmainargs : absolute = 1     ; the compiler's import for a main() with parameters: this start-up
                                                ; always passes them (plans/lean-start.md)
.ifdef __OOCC_LARGE__
        .export __oocc_model_large : absolute = 1       ; LARGE's marker (spec/abi-65816.md 9.1)
.else
        .export __oocc_model_medium : absolute = 1      ; MEDIUM's marker (spec/abi-65816.md 9.1)
        .export __oocc_model_small : absolute = 1       ; and its alias, which 1.0's small-model objects import
.endif
        .export __oo2_mark              ; void _oo2_mark(unsigned id): an RTL at $010004
        .export __oocc_exit             ; void _oocc_exit(int status), ../sys/oocc_sys.h
        .export _oocc_heap_lo, _oocc_heap_hi    ; char* const, ../stdlib/heap.c
        .import _main, _exit
        .import __callr0
        .import __CONSTRUCTOR_TABLE__, __CONSTRUCTOR_COUNT__     ; ld65's CONDES (oocc#116)
.ifdef __OOCC_LARGE__
        .import __DBANK_START__, __HEAP_START__, __HEAP_SIZE__
.else
        .import __RAMHI_START__, __RAMHI_SIZE__
.endif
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
r0        = $00                 ; C's pseudo-register r0, through D

; RUNCONS: run the constructor table (ld65's CONDES, oocc#116: spec/abi-65816.md section 13), its 4-byte
; entries in order, each called by __callr0 with nothing in A, its index kept on the stack. The table is in RODATA,
; read through DBR, which C runs with: so it runs once RODATA, DATA, BSS, D and DBR are as C needs them.
.macro  RUNCONS
        .local  next, done
        ldx     #0
next:   cpx     #__CONSTRUCTOR_COUNT__ * 4
        beq     done
        phx
        lda     .loword(__CONSTRUCTOR_TABLE__)+2,x      ; the entry's bank
        sta     r0+2
        lda     .loword(__CONSTRUCTOR_TABLE__),x        ; and its address
        sta     r0
        jsl     f:__callr0
        plx
        inx
        inx
        inx
        inx
        bra     next
done:
.endmacro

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
.ifdef __OOCC_LARGE__
        COPY    __RODATA_LOAD__, __RODATA_RUN__, __RODATA_SIZE__
        COPY    __DATA_LOAD__, __DATA_RUN__, __DATA_SIZE__
        pea     ^__DBANK_START__ * $0101        ; DBR = the data bank (9.3), before BSS is cleared through it
        plb                     ; (PLB pulls one byte; the second PLB the other)
        plb
        ldx     #0
        cpx     #__BSS_SIZE__
        beq     bssdone
        sep     #$20
        .a8
clear:  stz     .loword(__BSS_RUN__),x  ; upward: BSS may start at the bank's first byte
        inx
        cpx     #__BSS_SIZE__
        bne     clear
        rep     #$20
        .a16
bssdone:
        tsc
        sta     f:exit_sp       ; where _oocc_exit unwinds to
        RUNCONS                 ; the constructors, before main (oocc#116)
        pea     ^noargs         ; argv: a list holding only its null pointer, 4 bytes
        pea     .loword(noargs)
        lda     #0              ; argc
.else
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
        RUNCONS                 ; the constructors, before main (oocc#116)
        pea     noargs          ; argv: a list holding only its null pointer
        lda     #0              ; argc
.endif
        jsl     f:_main
        jsl     f:_exit         ; exit(main's result): no return

; void _oocc_exit(int status): the end of the program, from exit(), abort() and _Exit()
__oocc_exit:
        tay                     ; status
.ifdef __OOCC_LARGE__
        lda     f:exit_sp
.else
        lda     exit_sp
.endif
        tcs
        pla                     ; the monitor's S
        tcs
        tya
        pld
        plb
        plp                     ; the monitor's register widths, as it called
        rtl

        .rodata
.ifdef __OOCC_LARGE__
noargs:
        .dword  0
_oocc_heap_lo:                  ; the heap bank (HEAP), 4-byte pointers
        .dword  __HEAP_START__
_oocc_heap_hi:                  ; one past its end: HEAP stops a byte short of the bank's last (9.3)
        .dword  __HEAP_START__ + __HEAP_SIZE__
.else
noargs:
        .addr   0
_oocc_heap_lo:
        .addr   __BSS_RUN__ + __BSS_SIZE__
_oocc_heap_hi:
        .addr   __RAMHI_START__ + __RAMHI_SIZE__
.endif

        .bss
exit_sp:
        .res    2

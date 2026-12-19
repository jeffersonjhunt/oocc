; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc C1(a): the startup code for native 65816 programs run by run816 (util/run816), to spec/abi-65816.md.
; run816 calls it by JSL at $010000 in native mode with 16-bit registers, D = 0, DBR = 0 and S = $EFFF. It
; gives C its own direct page (not at 0, so that code assuming D = 0 fails here), sets DBR to 0 (section 2),
; calls main() and returns main's result to run816, whose exit code is A's low byte. (A function that leaves
; the stack unbalanced returns somewhere else by its RTL, so the run crashes or hangs: run816 exits 255 or 254.)
; Before main, it copies RODATA and DATA from the image in bank 1 to where they run in bank 0 (run816.cfg),
; since a data pointer reaches only bank 0 (section 2), and clears BSS (C1(b), C0's F9).
;
; C1(e2): main is called with the arguments run816 was given after the image (argv[0] the image's name),
; asked for through run816's mailbox (sys/sys.c's _oocc_args), and its result goes to exit() (the C
; library's, libsrc/), which runs the atexit functions, flushes the streams and ends in _oocc_exit
; here: S goes back to where this run of the startup saved it, and the status to run816. Each run of the
; startup keeps the S saved by the run before it on the stack, so a run started again (oocc_restart) exits back
; into the run that started it. The heap's bounds, for malloc(): from the end of BSS to the end of RAM0.
;
; C4(c): assembled with __OOCC_LARGE__ defined, the large data model's startup (spec/abi-65816.md section 9,
; lib/run816-large.cfg): RODATA and DATA are copied into the data bank (DBANK, bank 2) and BSS cleared there,
; DBR is set to the data bank before any C runs and is the data bank whenever C runs (9.3); it exports
; __oocc_model_large (9.1). run816 writes argv's pointers as 16-bit words, beside their strings in _oocc_argbuf
; (in the data bank); the startup widens them into an array of 4-byte pointers on the stack (bank 0), with the
; null pointer after them, and passes main its 4-byte address (9.7). The heap is a bank of its own (HEAP, bank 4),
; and its bounds are 4-byte pointers. exit_sp is in the data bank, reached by long addresses, as the startup is
; entered with the caller's DBR (run816's 0, or the data bank from oocc_restart).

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
        .export _oocc_restart = start   ; for test/oocc/c/bss.c: the startup run again from C
        .export _oocc_call_with_d, _oocc_get_d  ; for test/oocc/c/anyd.c
        .export __oocc_exit                     ; void _oocc_exit(int status), libsrc/sys/oocc_sys.h
        .export _oocc_heap_lo, _oocc_heap_hi    ; char* const, libsrc/stdlib/heap.c
        .import __callr0
        .import __CONSTRUCTOR_TABLE__, __CONSTRUCTOR_COUNT__     ; ld65's CONDES (oocc#116)
        .import _main, _exit
        .import __oocc_args, __oocc_argbuf      ; libsrc/sys/sys.c
.ifdef __OOCC_LARGE__
        .import __DBANK_START__, __HEAP_START__, __HEAP_SIZE__
.else
        .import __RAM0_START__, __RAM0_SIZE__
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

DPAGE   = $0300                 ; C's direct page: 64 bytes (section 5)
r0      = $00                   ; C's pseudo-register r0, through D (defined before use: direct page)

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

        .segment "STARTUP"
.ifdef __OOCC_LARGE__
start:  phd                     ; run816's D and DBR, given back at the end
        phb
        pea     DPAGE
        pld
        lda     f:exit_sp       ; the S an earlier run saved (BSS is cleared below)
        pha
        COPY    __RODATA_LOAD__, __RODATA_RUN__, __RODATA_SIZE__
        COPY    __DATA_LOAD__, __DATA_RUN__, __DATA_SIZE__
        pea     ^__DBANK_START__ * $0101        ; DBR = the data bank (9.3), before BSS is cleared through it
        plb                     ; (PLB pulls one byte; the second PLB the other)
        plb
        ldx     #0
        cpx     #__BSS_SIZE__
        beq     bssdone
        sep     #$20
clear:  stz     .loword(__BSS_RUN__),x  ; upward: BSS may start at the bank's first byte
        inx
        cpx     #__BSS_SIZE__
        bne     clear
        rep     #$20
bssdone:
        tsc
        sta     f:exit_sp       ; where _oocc_exit unwinds to
        RUNCONS                 ; the constructors, before argv and main (oocc#116)
        jsl     f:__oocc_args   ; argc, in A; argv's 16-bit pointers in _oocc_argbuf, beside their strings
        sta     r0              ; argc
        pea     $0000           ; argv[argc], the null pointer
        pea     $0000
        asl     a
        tax                     ; 2 * argc: argv[argc - 1] first, so that argv[0] ends at 1,s
        beq     widened
widen:  pea     ^__oocc_argbuf  ; the string's bank: run816 puts the strings beside the pointers
        dex
        dex
        lda     .loword(__oocc_argbuf),x        ; its 16 bits, through DBR
        pha
        cpx     #0
        bne     widen
widened:
        tsc
        inc     a               ; the array, at 1,s: bank 0
        pea     $0000           ; argv, stacked: its bank
        pha                     ; and its low word
        lda     r0              ; argc
        jsl     f:_main
        jsl     f:_exit         ; exit(main's result): no return

; void _oocc_exit(int status): the end of the program, from exit(), abort() and _Exit()
__oocc_exit:
        tay                     ; status
        lda     f:exit_sp
        tcs
        pla
        sta     f:exit_sp       ; the earlier run's S back
        tya
        plb
        pld
        rtl
.else
start:  phd                     ; run816's D and DBR, given back at the end
        phb
        pea     DPAGE
        pld
        pea     $0000
        plb                     ; DBR = 0 (PLB pulls one byte; the second PLB the other)
        plb
        lda     exit_sp         ; the S an earlier run saved (BSS is cleared below)
        pha
        COPY    __RODATA_LOAD__, __RODATA_RUN__, __RODATA_SIZE__
        COPY    __DATA_LOAD__, __DATA_RUN__, __DATA_SIZE__
        ldx     #__BSS_SIZE__
        beq     bssdone
        sep     #$20
clear:  stz     .loword(__BSS_RUN__-1),x
        dex
        bne     clear
        rep     #$20
bssdone:
        tsc
        sta     exit_sp         ; where _oocc_exit unwinds to
        RUNCONS                 ; the constructors, before argv and main (oocc#116)
        jsl     f:__oocc_args   ; argc, in A; argv in _oocc_argbuf
        pea     __oocc_argbuf   ; argv, stacked
        jsl     f:_main
        jsl     f:_exit         ; exit(main's result): no return

; void _oocc_exit(int status): the end of the program, from exit(), abort() and _Exit()
__oocc_exit:
        tay                     ; status
        lda     exit_sp
        tcs
        pla
        sta     exit_sp         ; the earlier run's S back
        tya
        plb
        pld
        rtl
.endif

; Test support for test/oocc/c/anyd.c (C1(d)), not part of a C library:
;
; int oocc_call_with_d(unsigned d, int (*f)(int), int arg): call f(arg) through __callr0 with D = d, and put D
; back. d comes in A, f at 4,s (4 bytes), arg at 8,s (spec/abi-65816.md section 3).
_oocc_call_with_d:
        phd                     ; the caller's D; the arguments move 2 further from S
        tcd                     ; D = d: r0 is now at d
        lda     6,s             ; f's low word
        sta     r0
        lda     8,s             ; f's bank
        sta     r0+2
        lda     10,s            ; arg, into A
        jsl     f:__callr0
        pld                     ; the caller's D (A, the result, is kept)
        rtl

; unsigned oocc_get_d(void): D
_oocc_get_d:
        tdc
        rtl

        .rodata
.ifdef __OOCC_LARGE__
_oocc_heap_lo:                  ; the heap bank (HEAP), 4-byte pointers
        .dword  __HEAP_START__
_oocc_heap_hi:                  ; one past its end: HEAP stops a byte short of the bank's last (9.3)
        .dword  __HEAP_START__ + __HEAP_SIZE__
.else
_oocc_heap_lo:
        .addr   __BSS_RUN__ + __BSS_SIZE__
_oocc_heap_hi:                  ; the heap ends where RAM0 does, $D000: the stack has the 8 KB above it, unguarded
        .addr   __RAM0_START__ + __RAM0_SIZE__
.endif

        .bss
exit_sp:
        .res    2

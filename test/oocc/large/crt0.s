; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc C4(b): a test-only startup for large-data-model programs (spec/abi-65816.md section 9) run by run816, for
; test/oocc/large/run.sh. The large model's library is C4(c)'s, so this is all a library-free test links besides
; the runtime helpers (libsrc/native816/rt816.s, model-free assembly): no argv, no exit(), no heap.
; run816 calls it by JSL at $010000 in native mode with 16-bit registers, D = 0, DBR = 0 and S = $EFFF. It gives C
; its own direct page at DPAGE (not at 0), copies RODATA and DATA from the image in bank 1 to where they run in the
; data bank (bank 2, large.cfg), clears BSS there, sets DBR to the data bank (9.3) and calls main(); main's result
; goes back to run816, whose exit code is A's low byte. With static data in bank 2 and the stack in bank 0, a
; pointer whose bank is lost, or taken from DBR, reaches the wrong bank.
;
; It exports __oocc_model_large (9.1), so only large-model objects link with it, and the test entries the
; library-free tests in test/oocc/c use: oocc_restart (bss.c: the startup run again from C) and oocc_call_with_d and
; oocc_get_d (anyd.c), as libsrc/native816/crt0.s has them.

        .setcpu "65816"
        .a16
        .i16

        .export __STARTUP__ : absolute = 1
        .export __oocc_model_large : absolute = 1       ; the large data model's (spec/abi-65816.md 9.1)
        .export _oocc_restart = start
        .export _oocc_call_with_d, _oocc_get_d
        .import __callr0
        .import _main
        .import __RODATA_LOAD__, __RODATA_RUN__, __RODATA_SIZE__
        .import __DATA_LOAD__, __DATA_RUN__, __DATA_SIZE__
        .import __BSS_RUN__, __BSS_SIZE__

; COPY seg: copy the segment's image to where it runs, by MVN (which sets DBR to the destination's bank)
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

        .segment "STARTUP"
start:  phd                     ; the caller's D and DBR, given back at the end
        phb
        pea     DPAGE
        pld
        COPY    __RODATA_LOAD__, __RODATA_RUN__, __RODATA_SIZE__
        COPY    __DATA_LOAD__, __DATA_RUN__, __DATA_SIZE__
        pea     ^__BSS_RUN__ * $0101    ; DBR = the data bank (9.3), before BSS is cleared through it
        plb                     ; (PLB pulls one byte; the second PLB the other)
        plb
        ldx     #__BSS_SIZE__
        beq     bssdone
        sep     #$20
clear:  stz     .loword(__BSS_RUN__-1),x        ; BSS doesn't start a bank (large.cfg), so no wrap
        dex
        bne     clear
        rep     #$20
bssdone:
        jsl     f:_main
        plb
        pld
        rtl

; Test support for test/oocc/c/anyd.c, as in libsrc/native816/crt0.s:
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

; oocc C1(a): the startup code for native 65816 programs run by run816 (util/run816), to spec/abi-65816.md.
; run816 calls it by JSL at $010000 in native mode with 16-bit registers, D = 0, DBR = 0 and S = $EFFF. It
; gives C its own direct page (not at 0, so that code assuming D = 0 fails here), sets DBR to 0 (section 2),
; calls main() and returns main's result to run816, whose exit code is A's low byte. (A function that leaves
; the stack unbalanced returns somewhere else by its RTL, so the run crashes or hangs: run816 exits 255 or 254.)
; Before main, it copies RODATA and DATA from the image in bank 1 to where they run in bank 0 (native.cfg),
; since a data pointer reaches only bank 0 (section 2), and clears BSS (C1(b), C0's F9). Not yet: main's
; arguments.

        .setcpu "65816"
        .a16
        .i16

        .export __STARTUP__ : absolute = 1
        .export _oocc_restart = start   ; for test/oocc/c/bss.c: the startup run again from C
        .import _main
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

        .segment "STARTUP"
start:  phd                     ; run816's D and DBR, given back at the end
        phb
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
clear:  stz     .loword(__BSS_RUN__-1),x
        dex
        bne     clear
        rep     #$20
bssdone:
        jsl     f:_main
        plb
        pld
        rtl

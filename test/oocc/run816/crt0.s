; oocc C1(a): the startup code for native 65816 programs run by run816 (util/run816), to spec/abi-65816.md.
; run816 calls it by JSL at $010000 in native mode with 16-bit registers, D = 0, DBR = 0 and S = $EFFF. It
; gives C its own direct page (not at 0, so that code assuming D = 0 fails here), sets DBR to 0 (section 2),
; calls main() and returns main's result to run816, whose exit code is A's low byte. (A function that leaves
; the stack unbalanced returns somewhere else by its RTL, so the run crashes or hangs: run816 exits 255 or 254.)
; Not yet: initialised data and BSS (C1(b), C0's F9), main's arguments.

        .setcpu "65816"
        .a16
        .i16

        .export __STARTUP__ : absolute = 1
        .import _main

DPAGE   = $0300                 ; C's direct page: 64 bytes (section 5)

        .segment "STARTUP"
start:  phd                     ; run816's D and DBR, given back at the end
        phb
        pea     DPAGE
        pld
        pea     $0000
        plb                     ; DBR = 0 (PLB pulls one byte; the second PLB the other)
        plb
        jsl     f:_main
        plb
        pld
        rtl

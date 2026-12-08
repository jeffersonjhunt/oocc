; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc C2: the OO-2 ROM's console calls for the native library (sys.c), through its jump table (oo-2 hw/bios.md):
; BIOS_PUTC and BIOS_GETC, which take and give A in 8 bits. C calls these with 16-bit registers (spec/abi-65816.md);
; each keeps the caller's P, D and DBR.

        .setcpu "65816"
        .a16
        .i16

        .export __oo2_putc, __oo2_getc

BIOS_PUTC = $FF0008             ; A (8 bits) to the console: COM1 and the screen
BIOS_GETC = $FF000C             ; wait for a key: A (8 bits), from COM1 or the USB keyboard

        .segment "LIBCODE"

; void _oo2_putc(int c): c in A
__oo2_putc:
        php
        sep     #$30
        .a8
        .i8
        jsl     BIOS_PUTC
        plp
        .a16
        .i16
        rtl

; int _oo2_getc(void): the key, 0-255
__oo2_getc:
        php
        sep     #$30
        .a8
        .i8
        jsl     BIOS_GETC
        plp
        .a16
        .i16
        and     #$00FF
        rtl

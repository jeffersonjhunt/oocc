; oocc C2: oodos's stage S1 trial's assembly for oocc (ca65), as its crt0.s has them for vbcc (D9: assembly in the
; compiler's own assembler, called from C and calling back into it), to oocc's convention (spec/abi-65816.md):
; the first argument in A (a 32-bit one in A and X), the rest from 4,s; the result in A (and X); X, Y and r0-r3
; scratch. And oo2_farcopy, for main816.c's RAM disk outside bank 0.

        .setcpu "65816"
        .a16
        .i16

        .export _s1_putc, _s1_mark, _s1_asm_sum, _oo2_farcopy
        .import _s1_callback, __oo2_putc, __oo2_mark

r0      = $00                   ; C's scratch pseudo-registers, through D
r1      = $04

        .code

; void s1_putc(int c): c in A, to COM1 and the screen by the ROM's BIOS_PUTC (the library's _oo2_putc)
_s1_putc:
        jml     f:__oo2_putc

; void s1_mark(unsigned id): the RTL at $010004 the harness stops at (oo2/crt0.s); id in A
_s1_mark:
        jml     f:__oo2_mark

; uint32_t s1_asm_sum(uint32_t a, uint16_t b, uint16_t c): s1_callback(a + b) + c.
; a in A (low word) and X (high word), b at 4,s and c at 6,s after the JSL's 3 bytes; the result in A and X.
_s1_asm_sum:
        clc
        adc     4,s
        bcc     :+
        inx
:       jsl     f:_s1_callback  ; A/X in, A/X out
        clc
        adc     6,s
        bcc     :+
        inx
:       rtl

; void oo2_farcopy(uint32_t dst, uint32_t src, unsigned n): n bytes from the 24-bit address src to dst, by words
; and a last byte, through r0 (dst) and r1 (src) with [dp],y. Neither may cross a bank.
; dst in A and X, src at 4,s, n at 8,s.
_oo2_farcopy:
        sta     r0
        stx     r0+2
        lda     4,s
        sta     r1
        lda     6,s
        sta     r1+2
        lda     8,s
        tax                     ; n
        ldy     #0
        cpx     #2
        bcc     last
words:  lda     [r1],y
        sta     [r0],y
        iny
        iny
        dex
        dex
        cpx     #2
        bcs     words
last:   cpx     #0
        beq     done
        sep     #$20
        .a8
        lda     [r1],y
        sta     [r0],y
        rep     #$20
        .a16
done:   rtl

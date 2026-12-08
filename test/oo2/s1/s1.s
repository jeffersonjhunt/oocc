; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc C2: oodos's stage S1 trial's assembly for oocc (ca65), as its crt0.s has them for vbcc (D9: assembly in the
; compiler's own assembler, called from C and calling back into it), to oocc's convention (spec/abi-65816.md):
; the first argument in A (a 32-bit one in A and X), the rest from 4,s; the result in A (and X); X, Y and r0-r3
; scratch. And oo2_farcopy, for main816.c's RAM disk outside bank 0.
;
; C4(d): assembled with __OOCC_LARGE__ defined for the large data model (spec/abi-65816.md section 9), where none of
; s1_putc, s1_mark and s1_asm_sum takes or returns a data pointer, and each keeps DBR (the data bank) as it is called
; with, so they are as above; oo2_farcopy isn't built, as main816.c copies by memcpy there.

        .setcpu "65816"
        .a16
        .i16

        .export _s1_putc, _s1_mark, _s1_asm_sum
.ifndef __OOCC_LARGE__
        .export _oo2_farcopy
.endif
        .import _s1_callback, __oo2_putc, __oo2_mark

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

.ifndef __OOCC_LARGE__
; void oo2_farcopy(uint32_t dst, uint32_t src, unsigned n): n bytes from the 24-bit address src to dst by a block
; move (C3(a), plans/c3-optimiser.md answer 4), 7 cycles a byte. MVN takes its banks as operands, so they are
; written into mvstub, in bank 0 data, for each call, and the stub is called; MVN leaves DBR at dst's bank, so
; DBR is kept around it. Neither address may cross a bank (MVN wraps within one).
; dst in A and X (its bank in X's low byte), src at 4,s and 6,s, n at 8,s.
_oo2_farcopy:
        tay                     ; Y = dst's address in its bank
        txa
        sep     #$20
        .a8
        sta     mvstub+1        ; MVN's first operand byte: the destination's bank
        lda     6,s
        sta     mvstub+2        ; its second: the source's
        rep     #$20
        .a16
        lda     4,s
        tax                     ; X = src's address in its bank
        lda     8,s
        beq     done            ; no bytes (MVN's count of 0 means one)
        dec     a
        phb
        jsl     f:mvstub
        plb
done:   rtl

        .data

; MVN dst,src, then RTL: the operands are written by oo2_farcopy (MVN's machine order: destination, then source)
mvstub: .byte   $54, $00, $00, $6B
.endif

; oocc: the entry of the freestanding library's test image (test/oocc/free/run.sh), in place of a crt0, as OODOS's
; OOFS.BIN has its own head.s: it is linked with lib/native816-free-large.lib and nothing else.
;
; run816 calls it by JSL at $010000 with D = 0 and DBR = 0. It:
;   - fills bank 0's page 0 with GUARD, and the bytes of C's direct page past the 64 a context gives the compiler
;     (spec/abi-65816.md section 5) with GUARD2, to see at the end that nothing reached them: a routine that assumes
;     D = 0 writes page 0, and one that strays past r7 writes the rest;
;   - sets D to DPAGE, a page that is neither 0 nor oocc's usual ($0300), and copies RODATA and DATA to the data
;     bank (bank 3), clears BSS, and sets DBR to it: neither D nor DBR is what a crt0 would leave;
;   - calls test_main(), and returns its result to run816 (the exit code is A's low byte), or GUARD_BAD if a guard
;     byte changed.
;
; irq, the IRQ handler run816 --irq-handler names, is spec/abi-65816.md section 8's stub as 9.8 has it for the large
; model: it keeps A, X, Y, DBR and D, sets D to its own direct page (IRQPAGE) and DBR to the data bank, and calls
; test_irq(pb), pb the interrupted code's bank (0 while a mem* stub runs: its MVN is on the stack, in bank 0).
;
; Exports for the C: irq_on() and irq_off() (CLI, SEI), and out(c), a byte to run816's ACIA ($00F000) by a long
; store, so whatever DBR is.

        .setcpu "65816"
        .a16
        .i16

        .export __STARTUP__ : absolute = 1
        .export irq
        .export _irq_on, _irq_off, _out
        .import _test_main, _test_irq
        .import __RODATA_LOAD__, __RODATA_RUN__, __RODATA_SIZE__
        .import __DATA_LOAD__, __DATA_RUN__, __DATA_SIZE__
        .import __BSS_RUN__, __BSS_SIZE__

DPAGE   = $2A00                 ; C's direct page
IRQPAGE = $2C00                 ; the IRQ handler's
GUARD   = $A5                   ; page 0's bytes
GUARD2  = $5A                   ; DPAGE's past $3F
GUARD_BAD = 250                 ; the exit code when a guard byte changed

; COPY: a segment's image to where it runs, by MVN (which leaves the destination's bank in DBR)
.macro  COPY    load, run, size
        .local  skip
        lda     #size
        beq     skip
        dec     a
        ldx     #.loword(load)
        ldy     #.loword(run)
        mvn     #^load, #^run
skip:
.endmacro

        .segment "STARTUP"
start:  phd                     ; run816's D and DBR, given back at the end
        phb
        sep     #$20
        .a8
        ldx     #$00FF
fill0:  lda     #GUARD
        sta     f:$000000,x
        cpx     #$0040
        bcc     :+
        lda     #GUARD2
        sta     f:DPAGE,x
:       dex
        bpl     fill0
        rep     #$20
        .a16
        pea     DPAGE
        pld
        COPY    __RODATA_LOAD__, __RODATA_RUN__, __RODATA_SIZE__
        COPY    __DATA_LOAD__, __DATA_RUN__, __DATA_SIZE__
        pea     ^__BSS_RUN__ * $0101    ; DBR = the data bank, before BSS is cleared through it
        plb
        plb
        ldx     #__BSS_SIZE__
        beq     bssdone
        sep     #$20
clear:  stz     .loword(__BSS_RUN__-1),x
        dex
        bne     clear
        rep     #$20
bssdone:
        jsl     f:_test_main
        tay                     ; the result, while the guards are checked
        sep     #$20
        .a8
        ldx     #$00FF
check:  lda     f:$000000,x
        cmp     #GUARD
        bne     bad
        cpx     #$0040
        bcc     :+
        lda     f:DPAGE,x
        cmp     #GUARD2
        bne     bad
:       dex
        bpl     check
        rep     #$20
        .a16
        tya
        bra     done
        .a8
bad:    rep     #$20
        .a16
        lda     #GUARD_BAD
done:   plb
        pld
        rtl

; The IRQ handler: entered with PB, PC and P pushed (native mode)
irq:    rep     #$30
        pha
        phx
        phy
        phb
        phd
        pea     IRQPAGE
        pld
        pea     ^__BSS_RUN__ * $0101    ; the data bank (9.8)
        plb
        plb
        lda     13,s            ; the interrupted PB: 9 bytes pushed above P (1) and PC (2)
        and     #$00FF
        jsl     f:_test_irq
        pld
        plb
        ply
        plx
        pla
        rti

_irq_on:
        cli
        rtl

_irq_off:
        sei
        rtl

; void out(char c): c in A
_out:   sep     #$20
        .a8
        sta     f:$00F000
        rep     #$20
        .a16
        rtl

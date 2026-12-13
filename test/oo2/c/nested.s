; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc C4(c): nested.c's interrupt hook on the OO-2 (plans/c4-large-data.md, C4(c) tests), assembled by lib.sh in
; the model nested.c is compiled in (__OOCC_LARGE__ for the large one). COM1's receive interrupt reaches the IRQ
; vector table's entry for the serial card (module 6, $00FF98: a JML into the BIOS, oo-2 hw/bios.md); nest_hook
; puts a JML to nest_irq there and keeps the BIOS's JML in oldjml. nest_irq is an interrupt stub as
; spec/abi-65816.md sections 8 and 9.8 have it: it saves A, X, Y, D and DBR, gives C its own direct page and DBR the
; data bank (0 in the small model), calls nest_inner() (nested.c: a memcpy in interrupt context), puts everything
; back and goes on to the BIOS's handler, which reads the key and returns by RTI.

        .setcpu "65816"
        .a16
        .i16
        .smart  off

        .export _nest_hook
        .import _nest_inner, _nest_count
.ifdef __OOCC_LARGE__
        .forceimport __oocc_model_large
.else
        .forceimport __oocc_model_medium
.endif

SER_ENTRY = $00FF98             ; the IRQ vector table's entry for module 6, COM1
HDP     = $3F80                 ; the handler's direct page: 64 bytes in the main one's page, past its 64

        .code

; void nest_hook(void)
_nest_hook:
        php
        sei
        lda     f:SER_ENTRY     ; the BIOS's JML, kept to go on to
        sta     f:oldjml
        lda     f:SER_ENTRY+2
        sta     f:oldjml+2
        lda     #<nest_irq * $100 + $5C ; JML nest_irq: the opcode and the low byte
        sta     f:SER_ENTRY
        lda     #^nest_irq * $100 + >nest_irq   ; its high byte and bank
        sta     f:SER_ENTRY+2
        plp
        cli                     ; the BIOS's interrupts on, as the monitor has them
        rtl

; Entered by the table's JML, in native mode, with the interrupted code's widths and registers
nest_irq:
        rep     #$30
        pha
        phx
        phy
        phd
        phb
        pea     HDP
        pld
        pea     ^_nest_count * $0101    ; DBR = the data bank (9.8): _nest_count's
        plb
        plb
        jsl     f:_nest_inner
        plb
        pld
        ply
        plx
        pla
oldjml: jml     $000000         ; the BIOS's JML, written by nest_hook: its handler ends in RTI

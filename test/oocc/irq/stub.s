; oocc: the interrupt test's handler stub (test/oocc/irq/run.sh; plans/r0-loop.md), spec/abi-65816.md section 8's
; (9.8 in the large model): run816 --irq-handler names irq_stub, the native IRQ vector's target. It keeps A, X, Y,
; DBR and D on the interrupted code's stack, gives the handler a direct page of its own (IRQPAGE: r0-r7 its own, not
; the interrupted code's) and DBR (0, or the large model's data bank), calls handler() by JSL, and puts it all back.
; Assembled with -D SHARED_D, it leaves D as the interrupted code had it: the must-fail variant, which run.sh
; requires to fail (the handler's r0-r3 are then the interrupted code's).
;
; Exports for the C: irq_on() and irq_off() (CLI, SEI).

        .setcpu "65816"
        .a16
        .i16

        .export irq_stub, _irq_on, _irq_off
        .import _handler
.ifdef __OOCC_LARGE__
        .import __DBANK_START__
        .forceimport __oocc_model_large
.else
        .forceimport __oocc_model_small
.endif

IRQPAGE = $2C00                 ; the handler's direct page, 64 bytes (section 5)

        .segment "CODE"

; entered with PB, PC and P pushed (native mode)
irq_stub:
        rep     #$30
        pha
        phx
        phy
        phb
        phd
.ifndef SHARED_D
        pea     IRQPAGE
        pld
.endif
.ifdef __OOCC_LARGE__
        pea     ^__DBANK_START__ * $0101        ; DBR = the data bank (9.8)
.else
        pea     $0000                           ; DBR = 0 (section 2)
.endif
        plb
        plb
        jsl     f:_handler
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

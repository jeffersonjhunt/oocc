; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc: the interrupt test's handler stub (test/oocc/irq/run.sh; plans/r0-loop.md), spec/abi-65816.md section 8's
; (9.8 in the large model): run816 --irq-handler names irq_stub, the native IRQ vector's target. It keeps A, X, Y,
; DBR and D on the interrupted code's stack, gives the handler a direct page of its own (IRQPAGE: r0-r7 its own, not
; the interrupted code's) and DBR (0, or the large model's data bank), calls handler() by JSL, and puts it all back.
; Assembled with -D SHARED_D, it leaves D as the interrupted code had it: the must-fail variant, which run.sh
; requires to fail (the handler's r0-r3 are then the interrupted code's). With -D SAVE_R03 as well, it keeps r0-r3
; (16 bytes) on the stack around the call, and nothing of r4-r7: run.sh requires that to pass, so r4-r7 survive an
; interrupt on the interrupted code's own direct page by the callee-saved rule alone (spec 5), the handler's callees
; putting back what they use (review F2).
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
        .forceimport __oocc_model_medium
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
.elseif .defined(SAVE_R03)
        pei     ($00)                           ; r0-r3, the interrupted code's scratch
        pei     ($02)
        pei     ($04)
        pei     ($06)
        pei     ($08)
        pei     ($0A)
        pei     ($0C)
        pei     ($0E)
.endif
.ifdef __OOCC_LARGE__
        pea     ^__DBANK_START__ * $0101        ; DBR = the data bank (9.8)
.else
        pea     $0000                           ; DBR = 0 (section 2)
.endif
        plb
        plb
        jsl     f:_handler
.if .defined(SHARED_D) .and .defined(SAVE_R03)
        pla
        sta     $0E
        pla
        sta     $0C
        pla
        sta     $0A
        pla
        sta     $08
        pla
        sta     $06
        pla
        sta     $04
        pla
        sta     $02
        pla
        sta     $00
.endif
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

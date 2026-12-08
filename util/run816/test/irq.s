; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; run816's --irq self-test (ci/check-run816.sh, linked by hostio.cfg; plans/oodos-kernel-asks.md): IRQs counted
; by a handler at $010002, the image's second instruction. It enables interrupts, waits until three have come or
; about 650,000 cycles have passed, and exits with the count: 1 under --irq alone, 3 with --irq-every; and 0 with
; --irq while it keeps I set (-D MASKED), since a held IRQ isn't taken. Without --irq no IRQ comes, and it exits 0.

        .setcpu "65816"
        .a16
        .i16

        .segment "CODE"
        bra     start
handler:                        ; $010002: --irq-handler 010002
        rep     #$30
        pha
        lda     f:count
        inc     a
        sta     f:count
        pla
        rti
start:  lda     #0
        sta     f:count
.ifndef MASKED
        cli
.endif
        ldx     #0
wait:   lda     f:count
        cmp     #3
        bcs     done
        dex
        bne     wait
done:   sei
        lda     f:count
        rtl
count:  .word   0

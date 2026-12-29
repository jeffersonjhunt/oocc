; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc#254: the threads' locked instructions and their direct page state, for <threads.h> (thrd.c, mtx.c) and the
; library's locks, in oodos.lib. Locks are taken in the program's own code by the card's locked TSB and TRB, 8 bits,
; as OODOS's own os.lib takes them (oodos's oodos2/lib/thlock.s; the oocs wiki's "OODOS threads and OOGS jobs",
; section 4), and OODOS is called only to sleep (TH_WAIT) or to wake (TH_WAKE), from mtx.c.
;
; unsigned __th_tsb(volatile void *b, unsigned mask)   the mask's bits set in the byte: 1 if any was set before
; unsigned __th_trb(volatile void *b, unsigned mask)   the mask's bits cleared in the byte: 1 if any was set before
; thrd_t thrd_current(void)                            the caller's thread ID, D+$30, from TH_SELF once
; unsigned __thrd_dp(void)                             the caller's D: the main thread's when it is __oodos_maind
; void *__tss_block(void), void __tss_setblock(void *) the thread's tss_ block, D+$32 (24 bits)
;
; The convention's (spec/abi-65816.md, sections 3 to 5 and 9): the pointer in A (low) and X (its bank), a second
; argument at 4,s, the result in A; DBR and D kept; r0 and r1 the callee's. TSB and TRB have neither a long nor an
; indexed mode, so the byte is reached by an absolute address through the data bank: the instruction (its opcode,
; the address's two bytes, then RTL) is put on the caller's stack, in bank 0, and run there with DBR the byte's
; bank (rmw). The stack is the thread's own, so no other thread sees the copy.

        .setcpu "65816"
        .forceimport __oocc_model_large

OS_CALL  = $00F800
TH_SELF  = $0416
DP_ID    = $30                          ; spec/abi-65816.md section 5
DP_TSS   = $32
r0       = $00
r1       = $04

OP_TSB  = $0C                           ; TSB abs
OP_TRB  = $1C                           ; TRB abs
OP_RTL  = $6B

        .export ___th_tsb, ___th_trb, _thrd_current, ___thrd_dp, ___tss_block, ___tss_setblock

        .segment "LIBCODE"
        .a16
        .i16

___th_tsb:
        sta     r0
        stx     r0+2
        lda     4,s
        and     #$00FF
        ora     #OP_TSB * $100
        tay
        jsr     rmw
        rtl

___th_trb:
        sta     r0
        stx     r0+2
        lda     4,s
        and     #$00FF
        ora     #OP_TRB * $100
        tay
        jsr     rmw
        rtl

_thrd_current:
        lda     z:DP_ID
        beq     @ask
        rtl
@ask:   ldx     #TH_SELF                ; A the caller's ID (never an error)
        jsl     f:OS_CALL
        sta     z:DP_ID
        rtl

___thrd_dp:
        tdc
        rtl

___tss_block:
        lda     z:DP_TSS+2
        and     #$00FF
        tax
        lda     z:DP_TSS
        rtl

___tss_setblock:
        sta     z:DP_TSS
        txa
        sep     #$20
        .a8
        sta     z:DP_TSS+2
        rep     #$20
        .a16
        rtl

; rmw: the byte at r0 (24 bits) changed by the locked TSB or TRB, Y's high byte the opcode and its low byte the
; mask, the instruction run from the stack with DBR the byte's bank. A 1 if any of the mask's bits was set before,
; else 0. X changed; Y and r0 kept; r1 changed.
rmw:
        .a16
        phb
        sep     #$20
        .a8
        lda     r0+2
        pha
        plb
        rep     #$20
        .a16
        lda     r0+1                    ; the code, its last bytes first: the address's high byte, then RTL
        and     #$00FF
        ora     #OP_RTL * $100
        pha
        lda     r0                      ; then the opcode, then the address's low byte
        xba
        and     #$FF00
        sta     r1
        tya
        xba
        and     #$00FF
        ora     r1
        pha
        phk                             ; the code's RTL comes back to @back
        per     @back - 1
        sep     #$20
        .a8
        lda     #0                      ; and this RTL goes to the code, in bank 0: its address less 1
        pha
        rep     #$20
        .a16
        tsc
        clc
        adc     #4
        pha
        sep     #$20
        .a8
        tya                             ; A: the mask
        rtl
@back:  beq     @clr                    ; (Z: the byte AND the mask, before)
        lda     #1
        bra     @out
@clr:   lda     #0
@out:   rep     #$20
        .a16
        and     #$00FF
        plx                             ; the code taken off the stack
        plx
        plb
        rts

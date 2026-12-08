; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc C4(c): the large data model's block moves between any banks (spec/abi-65816.md 9.7; plans/c4-large-data.md,
; the owner's answer 4 (c), and their "i" on its measurement), for memcpy.s, memmove.s and memset.s. MVN and MVP take
; their banks as operands, so a move between banks known only at run time runs from a stub built on the stack for
; each call:
;
;     MVN (or MVP) dst,src     3 bytes: the opcode, the destination's bank, the source's
;     JML back                 4 bytes: back to the function that built it
;
; entered by RTL to its address less 1 (bank 0: the stack's), with that address and its bank (0) pushed below it.
; Each call has its own stub, so a call from an interrupt handler while another is under way is safe (a stub in the
; data bank, rewritten per call, would not be). The stub is above S while it runs, so an interrupt in the middle of
; the move (MVN is interruptible) pushes below it and returns into it. It costs 27 cycles a call more than a stub
; in the data bank (test/oocc/measure/farmove.sh), the same 7 cycles a byte.
;
; Use: PHB (MVN leaves the destination's bank in DBR); A = the source's bank (high byte 0) and r0+2 the
; destination's; STUB op, back; X, Y and A set for the move; RTL. The stub jumps to back, where LEAVE takes it off
; and gives DBR back. Between PHB and the RTL, eleven bytes are pushed: arguments at n,s on entry are at n+11,s for
; the RTL.

; STUB op, back: push the stub, op ($54 MVN or $44 MVP) with the banks (the source's in A, the destination's in
; r0+2) and JML back, and below it the address RTL enters it by; A is lost
.macro  STUB    op, back
        pea     ^back * $100 + >back    ; JML's high byte and bank
        pea     <back * $100 + $5C      ; JML, and its low byte
        xba
        ora     r0+2            ; the destination's bank, then the source's: MVN's operands as they lie
        pha
        pea     op * $100       ; the opcode, after the bank (0) of the address RTL takes
        tsc
        inc     a               ; the stub's address less 1
        pha
.endmacro

; LEAVE: at back, the stub's seven bytes off the stack and DBR given back
.macro  LEAVE
        tsc
        clc
        adc     #7
        tcs
        plb
.endmacro

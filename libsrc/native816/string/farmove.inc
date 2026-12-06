; oocc C4(c): the large data model's block moves between any banks (spec/abi-65816.md 9.7; plans/c4-large-data.md,
; the owner's answer 4 (c)), for memcpy.s, memmove.s and memset.s. MVN and MVP take their banks as operands, so a
; move between banks known only at run time runs from a stub built on the stack for each call:
;
;     MVN (or MVP) dst,src     3 bytes: the opcode, the destination's bank, the source's
;     RTL                      back to the caller of the stub
;
; entered by RTL to its address less 1 (bank 0: the stack's), with the return address pushed below it, as a JSL
; would. Each call has its own stub, so a call from an interrupt handler while another is under way is safe (a stub
; in the data bank, rewritten per call, would not be). The stub is above S while it runs, so an interrupt in the
; middle of the move (MVN is interruptible) pushes below it and returns into it.
;
; Use: PHB (MVN leaves the destination's bank in DBR); A = the source's bank (high byte 0) and r0+2 the
; destination's; STUB op; ENTER label; X, Y and A set for the move; RTL. The stub returns to label, where PLA, PLA
; takes it off and PLB gives DBR back. Between PHB and the RTL, eleven bytes are pushed: arguments at n,s on entry
; are at n+11,s for the RTL.

; STUB op: push the stub, op ($54 MVN or $44 MVP) and the banks: the source's in A, the destination's in r0+2
.macro  STUB    op
        ora     #$6B00          ; RTL, after the source's bank
        pha
        lda     r0+2            ; the destination's bank, after the opcode
        xba
        ora     #op
        pha                     ; the stub, at 1,s
.endmacro

; ENTER ret: push ret's address less 1 (for the stub's RTL) and then the stub's address less 1 in bank 0 (for the
; RTL that enters it); A is lost
.macro  ENTER   ret
        tsc                     ; the stub's address less 1 (it is at 1,s)
        pea     ^ret * $100 + >(ret - 1)        ; ret's bank and high byte
        pea     <(ret - 1) * $100               ; ret's low byte, after the stub's bank, 0
        pha                     ; the stub's address less 1, its bank (0) above it
.endmacro

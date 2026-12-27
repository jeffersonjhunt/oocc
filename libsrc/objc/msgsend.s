; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc 2.0's groundwork (oocc#117): the Objective-C messenger, written from doc/design/objc-message-send.md
; (section 3) and spec/abi-65816.md section 14. Four entries, called by JSL with the method's own prototype:
;
;   __objc_msgSend            self in A (low word) and X (bank), _cmd at 4,s, the method's arguments above
;   __objc_msgSend_stk        A and X: a struct result's hidden address (or 0), passed on; self at 4,s, _cmd at 8,s;
;                             Y the result's size, for a hidden address (oocc#117, R243-6)
;   __objc_msgSendSuper       as __objc_msgSend, with Y the low word of the class to search from
;   __objc_msgSendSuper_stk   as __objc_msgSend_stk, with Y as above
;
; Each finds the method in the cache (cache.s), keyed by the class's low word and the selector (every class record
; is in one bank), or by __objc_lookup (lookup.c), which fills the entry, and leaves by RTL into the method with the
; stack as the caller left it: the method sees what a direct JSL to it would have left, and returns to the caller
; itself. A nil self returns A and X as 0 (as they came, for the _stk entries) without calling anything; for
; __objc_msgSend_stk with a hidden address, the result's Y bytes there are zeroed first (oocc#117: a nil send gives 0;
; a super send's self, a method's, is never nil). Uses r0 to
; r2 and Y (scratch at a call); keeps D, DBR and r3 to r7. Model-free: the same code serves MEDIUM and LARGE.

        .setcpu "65816"
        .a16
        .i16
        .export __objc_msgSend, __objc_msgSend_stk, __objc_msgSendSuper, __objc_msgSendSuper_stk
        .import __objc_cache, __objc_cache_mask, __objc_lookup

r0      = $00
r1      = $04
r2      = $08

; Probe the cache for the class's low word in A and Y and the selector at SELOFF,s, with r0 the receiver; on a hit,
; push the method's address less 1 for the RTL (bank, high byte, low byte), else branch to MISS with X the entry
.macro  probe   seloff, miss
        eor     seloff,s
        and     #__objc_cache_mask
        tax
        lda     seloff,s
        cmp     f:__objc_cache,x
        bne     miss
        tya
        cmp     f:__objc_cache+2,x
        bne     miss
        lda     f:__objc_cache+5,x      ; the bank and the high byte
        pha
        sep     #$20
        lda     f:__objc_cache+4,x      ; the low byte
        pha
        rep     #$20
.endmacro

; The miss: save the pair KEEP (r0: self; r2: the hidden address) on the stack, call __objc_lookup (Class, SEL, the
; entry's offset, bit 15 set for a _stk entry's send, so that a method not found is __objc_forward_stk's) with the
; class's low word in Y and its bank the receiver's isa's (all classes share a bank), and push the method it returns
; less 1, as probe does. SELOFF is the selector's offset at entry.
.macro  lookup  keep, seloff
        sty     r1
        pei     (keep+2)
        pei     (keep)
.if keep = r2
        txa
        ora     #$8000
        pha                             ; the entry's offset, a _stk entry's: the third argument
.else
        phx                             ; the entry's offset: the third argument
.endif
        lda     seloff+6,s              ; _cmd: the second
        pha
        ldy     #2
        lda     [r0],y                  ; the isa's bank: the class's
        tax
        lda     r1
        jsl     f:__objc_lookup         ; the method, in A and X
        ply
        ply
        dec     a                       ; RTL adds 1, within the bank
        sta     r1
        stx     r1+2
        pla
        sta     keep
        pla
        sta     keep+2
        lda     r1+1                    ; the bank and the high byte
        pha
        sep     #$20
        lda     r1                      ; the low byte
        pha
        rep     #$20
.endmacro

; The _stk entries' start: keep A and X in r2, and self (at 4,s) in r0; Z set if it is nil
.macro  stkself
        sta     r2
        stx     r2+2
        lda     4,s
        sta     r0
        lda     6,s
        sta     r0+2
        ora     r0
.endmacro

        .segment "LIBCODE"

; ---- self in A and X

__objc_msgSend:
        sta     r0
        stx     r0+2
        ora     r0+2
        beq     nil
        lda     [r0]                    ; the isa's low word
        tay
send:   probe   4, miss
        lda     r0
        ldx     r0+2
        rtl                             ; into the method
nil:    tax                             ; A is 0
        rtl
miss:   lookup  r0, 4
        lda     r0
        ldx     r0+2
        rtl

__objc_msgSendSuper:
        sta     r0
        stx     r0+2
        ora     r0+2
        beq     nil
        tya
        bra     send

; ---- self at 4,s: A and X passed on

__objc_msgSend_stk:
        stkself
        beq     nilstk
        lda     [r0]
        tay
sendstk:
        probe   8, missstk
        lda     r2
        ldx     r2+2
        rtl
missstk:
        lookup  r2, 8
        lda     r2
        ldx     r2+2
        rtl                             ; into the method

__objc_msgSendSuper_stk:
        stkself
        beq     nilsup                  ; (Y is the class: nothing is zeroed)
        tya
        bra     sendstk

; ---- the _stk entries' nil self

nilstk: lda     r2                      ; the hidden address, or 0 (a variadic method)
        ora     r2+2
        beq     nilsup
        sep     #$20
        .a8
        lda     #0
zero:   dey                             ; Y bytes, the last first (Y is 3 or more: section 3)
        sta     [r2],y
        bne     zero
        rep     #$20
        .a16
nilsup: lda     r2
        ldx     r2+2
        rtl

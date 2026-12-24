; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc 2.0's groundwork (oocc#117, doc/design/objc-message-send.md section 3): the method cache, and _objc_flush.
; One direct-mapped table of 128 entries of 8 bytes, in BSS (crt0 clears it): the selector (2 bytes), the class's
; low word (2), the method's address less 1, low byte first (3), a pad byte. An entry with selector 0 is empty.
; msgsend.s indexes it by (isa ^ sel) & __objc_cache_mask. A program that wants another size links a module of its
; own that exports both symbols, with the mask (entries - 1) * 8, before the library: at most 4,096 entries, since
; bit 15 of an entry's offset is the messenger's flag for a _stk send's miss (oocc#184).
; Model-free: reached by long addressing only.

        .setcpu "65816"
        .a16
        .i16
        .export __objc_cache, __objc_cache_mask, __objc_flush

ENTRIES = 128
__objc_cache_mask = (ENTRIES - 1) * 8

        .segment "BSS"
__objc_cache:
        .res    ENTRIES * 8

        .segment "LIBCODE"

; void _objc_flush (void): empty every entry (its selector 0)
__objc_flush:
        ldx     #__objc_cache_mask
@next:  lda     #0
        sta     f:__objc_cache,x
        txa
        sec
        sbc     #8
        tax
        bpl     @next
        rtl

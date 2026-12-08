; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc: ca65's define-style macro with an empty parameter list, `.define X ()', which cc65 2.19 took and upstream
; later refused (UPSTREAM-BUGS.md; plans/o816-layouts.md, the owner's answer 4). oodos's GW-BASIC uses the form:
; `.define GXA () [GXP]' can't drop its `()', since `.define GXA (GXP)' would make GXP a parameter. test/oocc/run.sh
; assembles this and compares its bytes with 2.19's (as oodos measured them) and with what the other forms give.
        .setcpu "65816"
GXP     =       $10
.define GXA () [GXP]
.define GXB () (GXP)
.define ADD(p1, p2) p1 + p2
.define K 5
.macro  NOP2
        nop
        nop
.endmacro
        lda     GXA             ; A7 10
        lda     GXA ,y          ; B7 10
        lda     GXB             ; B2 10
        lda     GXB ,y          ; B1 10
        lda     #ADD(1, 2)      ; A9 03
        lda     #K              ; A9 05
        NOP2                    ; EA EA

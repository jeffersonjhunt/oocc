; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc C1(a), step 3: the stack measurement (plans/c1-codegen.md; intake answer 3).
; The same three C functions hand-compiled as a non-optimising code generator would, three ways:
;   STYLE=1  HW:  the hardware stack, stack-relative addressing, caller pops (spec/abi-65816.md)
;   STYLE=2  SW:  cc65's software stack carried to 16 bits: sp on the direct page, args pushed left to right,
;                 callee pops; pushes inline (dec sp / dec sp / sta (sp)), cc65's best case, not its pushax helper
;   STYLE=3  REG: as HW, but the first argument in A
; TEST=1: y = add(i, 40) for i = 0..999      (exit 1039 & $FF = 15)
; TEST=2: s = sum(arr, 100) ten times, arr[k] = k   (exit 4950 & $FF = 86)
; TEST=3: fib(15)                                (exit 610 & $FF = 98)
; Built and run by measure.sh; the sizes are printed by the assembler (.out).

        .p816
        .smart  -
        .a16
        .i16

r0      = $00                   ; the pseudo-registers, through D
sp      = $20                   ; STYLE 2's software stack pointer
DPAGE   = $0300
SSTACK  = $8000                 ; STYLE 2's software stack top (bank 0)

        .segment "BSS"
_i:     .res 2
_y:     .res 2
_k:     .res 2
_arr:   .res 200

        .segment "CODE"
entry:  phd
        lda     #DPAGE
        tcd
        lda     #SSTACK
        sta     sp
        ldx     #0              ; arr[k] = k
@init:  txa
        lsr     a
        sta     _arr,x
        inx
        inx
        cpx     #200
        bne     @init

.if TEST = 1
        stz     _i
t1:
call_start:
  .if STYLE = 1
        lda     #40
        pha
        lda     _i
        pha
        jsl     f:_add
        ply
        ply
  .elseif STYLE = 2
        lda     _i
        dec     sp
        dec     sp
        sta     (sp)
        lda     #40
        dec     sp
        dec     sp
        sta     (sp)
        jsl     f:_add
  .else
        lda     #40
        pha
        lda     _i
        jsl     f:_add
        ply
  .endif
call_end:
        sta     _y
        lda     _i
        inc     a
        sta     _i
        cmp     #1000
        bne     t1
        lda     _y
.elseif TEST = 2
        stz     _k
t2:
call_start:
  .if STYLE = 2
        lda     #_arr
        dec     sp
        dec     sp
        sta     (sp)
        lda     #100
        dec     sp
        dec     sp
        sta     (sp)
        jsl     f:_sum
  .else
        lda     #100
        pha
        lda     #_arr
        pha
        jsl     f:_sum
        ply
        ply
  .endif
call_end:
        sta     _y
        lda     _k
        inc     a
        sta     _k
        cmp     #10
        bne     t2
        lda     _y
.else
call_start:
  .if STYLE = 1
        lda     #15
        pha
        jsl     f:_fib
        ply
  .elseif STYLE = 2
        lda     #15
        dec     sp
        dec     sp
        sta     (sp)
        jsl     f:_fib
  .else
        lda     #15
        jsl     f:_fib
  .endif
call_end:
.endif
        pld
        rtl

; ---------------------------------------------------------------- int add(int a, int b) { return a + b; }
_add:
.if STYLE = 1
        lda     4,s
        clc
        adc     6,s
        rtl
.elseif STYLE = 2                ; b at (sp), a at 2,(sp)
        ldy     #2
        lda     (sp),y
        clc
        adc     (sp)
        tay
        lda     sp
        clc
        adc     #4
        sta     sp
        tya
        rtl
.else                            ; a in A, b at 4,s
        clc
        adc     4,s
        rtl
.endif
add_end:

; ---------------------------------------------------------------- int sum(int *p, int n)
;  { int s = 0, i; for (i = 0; i < n; i++) s += p[i]; return s; }
_sum:
.if STYLE = 2                    ; after the locals: s 0, i 2, n 4, p 6
        lda     sp
        sec
        sbc     #4
        sta     sp
        lda     #0
        sta     (sp)
        lda     #0
        ldy     #2
        sta     (sp),y
@loop:  ldy     #2
        lda     (sp),y
        ldy     #4
        cmp     (sp),y
        bcs     @done
        ldy     #2
        lda     (sp),y
        asl     a
        ldy     #6
        clc
        adc     (sp),y
        sta     r0
        lda     (r0)
        clc
        adc     (sp)
        sta     (sp)
        ldy     #2
        lda     (sp),y
        inc     a
        sta     (sp),y
        bra     @loop
@done:  lda     (sp)
        tay
        lda     sp
        clc
        adc     #8
        sta     sp
        tya
        rtl
.else                            ; s 1,s  i 3,s  return 5-7,s  p 8,s  n 10,s
        tsc
        sec
        sbc     #4
        tcs
        lda     #0
        sta     1,s
        lda     #0
        sta     3,s
@loop:  lda     3,s
        cmp     10,s
        bcs     @done
        lda     3,s
        asl     a
        tay
        lda     (8,s),y
        clc
        adc     1,s
        sta     1,s
        lda     3,s
        inc     a
        sta     3,s
        bra     @loop
@done:  lda     1,s
        tay
        tsc
        clc
        adc     #4
        tcs
        tya
        rtl
.endif
sum_end:

; ---------------------------------------------------------------- int fib(int n)
;  { return n < 2 ? n : fib(n - 1) + fib(n - 2); }
_fib:
.if STYLE = 1
        lda     4,s
        cmp     #2
        bcs     @rec
        rtl
@rec:   lda     4,s
        dec     a
        pha
        jsl     f:_fib
        ply
        pha                     ; fib(n-1): n is now at 6,s
        lda     6,s
        sec
        sbc     #2
        pha
        jsl     f:_fib
        ply
        clc
        adc     1,s
        ply
        rtl
.elseif STYLE = 2                ; n at (sp)
        lda     (sp)
        cmp     #2
        bcs     @rec
        inc     sp
        inc     sp
        rtl
@rec:   lda     (sp)
        dec     a
        dec     sp
        dec     sp
        sta     (sp)
        jsl     f:_fib
        dec     sp
        dec     sp
        sta     (sp)            ; fib(n-1): n is now at 2,(sp)
        ldy     #2
        lda     (sp),y
        sec
        sbc     #2
        dec     sp
        dec     sp
        sta     (sp)
        jsl     f:_fib
        clc
        adc     (sp)
        tay
        lda     sp
        clc
        adc     #4
        sta     sp
        tya
        rtl
.else                            ; n in A
        cmp     #2
        bcs     @rec
        rtl
@rec:   pha
        dec     a
        jsl     f:_fib
        pha                     ; fib(n-1): n is now at 3,s
        lda     3,s
        sec
        sbc     #2
        jsl     f:_fib
        clc
        adc     1,s
        ply
        ply
        rtl
.endif
fib_end:

        .out    .sprintf("bytes: call %d add %d sum %d fib %d", call_end - call_start, add_end - _add, sum_end - _sum, fib_end - _fib)

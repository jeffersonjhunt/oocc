    .code

.if (.cpu .bitand CPU_ISET_6502)
    .scope
    ; regular basic 6502 (legal) instruction set
LABEL0:
    brk             ; $00
    ora ($12,x)     ; $01
    ora $12         ; $05
    asl $12         ; $06
    php             ; $08
    ora #$12        ; $09
    asl a           ; $0a
    ora $1234       ; $0d
    asl $1234       ; $0e
    bpl LABEL0      ; $10
    ora ($12),y     ; $11
    ora $12,x       ; $15
    asl $12,x       ; $16
    clc             ; $18
    ora $1234,y     ; $19
    ora $1234,x     ; $1d
    asl $1234,x     ; $1e
    jsr $1234       ; $20
    and ($12,x)     ; $21
    bit $12         ; $24
    and $12         ; $25
    rol $12         ; $26
    plp             ; $28
    and #$12        ; $29
    rol a           ; $2a
    bit $1234       ; $2c
    and $1234       ; $2d
    rol $1234       ; $2e
    bmi LABEL       ; $30
    and ($12),y     ; $31
    and $12,x       ; $35
    rol $12,x       ; $36
    sec             ; $38
    and $1234,y     ; $39
    and $1234,x     ; $3d
    rol $1234,x     ; $3e
    rti             ; $40
    eor ($12,x)     ; $41
    eor $12         ; $45
    lsr $12         ; $46
    pha             ; $48
    eor #$12        ; $49
    lsr a           ; $4a
    jmp $1234       ; $4c
    eor $1234       ; $4d
    lsr $1234       ; $4e
    bvc LABEL       ; $50
    eor ($12),y     ; $51
    eor $12,x       ; $55
    lsr $12,x       ; $56
    cli             ; $58
    eor $1234,y     ; $59
    eor $1234,x     ; $5d
    lsr $1234,x     ; $5e
    rts             ; $60
    adc ($12,x)     ; $61
    adc $12         ; $65
    ror $12         ; $66
    pla             ; $68
    adc #$12        ; $69
    ror a           ; $6a
    jmp ($1234)     ; $6c
    adc $1234       ; $6d
    ror $1234       ; $6e
    bvs LABEL       ; $70
    adc ($12),y     ; $71
    adc $12,x       ; $75
    ror $12,x       ; $76
    sei             ; $78
    adc $1234,y     ; $79
    adc $1234,x     ; $7d
    ror $1234,x     ; $7e
LABEL:
    sta ($12,x)     ; $81
    sty $12         ; $84
    sta $12         ; $85
    stx $12         ; $86
    dey             ; $88
    txa             ; $8a
    sty $1234       ; $8c
    sta $1234       ; $8d
    stx $1234       ; $8e
    bcc LABEL       ; $90
    sta ($12),y     ; $91
    sty $12,x       ; $94
    sta $12,x       ; $95
    stx $12,y       ; $96
    tya             ; $98
    sta $1234,y     ; $99
    txs             ; $9a
    sta $1234,x     ; $9d
    ldy #$12        ; $a0
    lda ($12,x)     ; $a1
    ldx #$12        ; $a2
    ldy $12         ; $a4
    lda $12         ; $a5
    ldx $12         ; $a6
    tay             ; $a8
    lda #$12        ; $a9
    tax             ; $aa
    ldy $1234       ; $ac
    lda $1234       ; $ad
    ldx $1234       ; $ae
    bcs LABEL       ; $b0
    lda ($12),y     ; $b1
    ldy $12,x       ; $b4
    lda $12,x       ; $b5
    ldx $12,y       ; $b6
    clv             ; $b8
    lda $1234,y     ; $b9
    tsx             ; $ba
    ldy $1234,x     ; $bc
    lda $1234,x     ; $bd
    ldx $1234,y     ; $be
    cpy #$12        ; $c0
    cmp ($12,x)     ; $c1
    cpy $12         ; $c4
    cmp $12         ; $c5
    dec $12         ; $c6
    iny             ; $c8
    cmp #$12        ; $c9
    dex             ; $ca
    cpy $1234       ; $cc
    cmp $1234       ; $cd
    dec $1234       ; $ce
    bne LABEL       ; $d0
    cmp ($12),y     ; $d1
    cmp $12,x       ; $d5
    dec $12,x       ; $d6
    cld             ; $d8
    cmp $1234,y     ; $d9
    cmp $1234,x     ; $dd
    dec $1234,x     ; $de
    cpx #$12        ; $e0
    sbc ($12,x)     ; $e1
    cpx $12         ; $e4
    sbc $12         ; $e5
    inc $12         ; $e6
    inx             ; $e8
    sbc #$12        ; $e9
    nop             ; $ea
    cpx $1234       ; $ec
    sbc $1234       ; $ed
    inc $1234       ; $ee
    beq LABEL1      ; $f0
    sbc ($12),y     ; $f1
    sbc $12,x       ; $f5
    inc $12,x       ; $f6
    sed             ; $f8
    sbc $1234,y     ; $f9
    sbc $1234,x     ; $fd
    inc $1234,x     ; $fe
LABEL1:
    .endscope
.endif


;------------------------------------------------------------------------------
; The 65sc02 is the original CMOS re-design of the 6502.
;
;      65SC02
;
; $04  tsb zp
; $0c  tsb abs16
; $12  ora (zp)
; $14  trb zp
; $1a  inc
; $1c  trb abs16
; $32  and (zp)
; $34  bit zp, x
; $3a  dec
; $3c  bit abs16, x
; $52  eor (zp)
; $5a  phy
; $64  stz zp
; $72  adc (zp)
; $74  stz zp, x
; $7a  ply
; $7c  jmp (abs16, x)
; $80  bra rel8
; $89  bit #imm8
; $92  sta (zp)
; $9c  stz abs16
; $9e  stz abs16, x
; $b2  lda (zp)
; $d2  cmp (zp)
; $da  phx
; $f2  sbc (zp)
; $fa  plx

.if (.cpu .bitand CPU_ISET_65SC02)
    .scope
    ; 65c02 instruction set adds some extra legal instructions to 6502
    tsb $12         ; $04
    tsb $1234       ; $0c
    ora ($12)       ; $12
    trb $12         ; $14
    inc a           ; $1a
    trb $1234       ; $1c
    and ($12)       ; $32
    bit $12,x       ; $34
    dec a           ; $3a
    bit $1234,x     ; $3c
    eor ($12)       ; $52
    phy             ; $5a
    stz $12         ; $64
    adc ($12)       ; $72
    stz $12,x       ; $74
    ply             ; $7a
    jmp ($1234)     ; $7c
LABEL:
    bra LABEL       ; $80
    bit #$12        ; $89
    sta ($12)       ; $92
    stz $1234       ; $9c
    stz $1234,x     ; $9e
    lda ($12)       ; $b2
    cmp ($12)       ; $d2
    phx             ; $da
    sbc ($12)       ; $f2
    plx             ; $fa
    .endscope
.endif


; The R65C02 is a superset of the 65C02. It adds bit manipulation instructions:
.if (.cpu .bitand CPU_ISET_65C02)

    ; R65C02 instruction set adds some extra legal instructions to 65C02
    rmb0 $12            ; $07
    bbr0 $12, LABEL3    ; $0f
    rmb1 $12            ; $17
    bbr1 $12, LABEL3    ; $1f
    rmb2 $12            ; $27
    bbr2 $12, LABEL3    ; $2f
    rmb3 $12            ; $37
    bbr3 $12, LABEL3    ; $3f
    rmb4 $12            ; $47
    bbr4 $12, LABEL3    ; $4f
    rmb5 $12            ; $57
    bbr5 $12, LABEL3    ; $5f
    rmb6 $12            ; $67
    bbr6 $12, LABEL3    ; $6f
    rmb7 $12            ; $77
    bbr7 $12, LABEL3    ; $7f
LABEL3:
    smb0 $12            ; $87
    bbs0 $12, LABEL3    ; $8f
    smb1 $12            ; $97
    bbs1 $12, LABEL3    ; $9f
    smb2 $12            ; $a7
    bbs2 $12, LABEL3    ; $af
    smb3 $12            ; $b7
    bbs3 $12, LABEL3    ; $bf
    smb4 $12            ; $c7
    bbs4 $12, LABEL3    ; $cf
    smb5 $12            ; $d7
    bbs5 $12, LABEL3    ; $df
    smb6 $12            ; $e7
    bbs6 $12, LABEL3    ; $ef
    smb7 $12            ; $f7
    bbs7 $12, LABEL3    ; $ff

.endif


; The W65C02 is a superset of the R65C02. It only adds two instructions:
.if (.cpu .bitand CPU_ISET_W65C02)
    wai             ; $cb
    stp             ; $db
.endif


.if (.cpu .bitand CPU_ISET_65816)

    .smart  -                       ; Stop being smart

    .A8 ; akku 8 bit
    .I8 ; index registers 8 bit

    .scope
    cop $12             ; $02  coprocessor operation
    ora $12, s          ; $03
    ora [$12]           ; $07
    phd                 ; $0b  push direct page register
    ora $123456         ; $0f
    ora ($12, s), y     ; $13
    ora [$12], y        ; $17
    tcs                 ; $1b  transfer C to stack pointer
    ora $123456, x      ; $1f
    jsl $123456         ; $22
    and $12, s          ; $23
    and [$12]           ; $27
    pld                 ; $2b  pull direct page register
    and $123456         ; $2f
    and ($12, s), y     ; $33
    and [$12], y        ; $37
    tsc                 ; $3b  transfer stack pointer to C
    and $123456, x      ; $3f
    wdm $12             ; $42  (reserved for future expansion)
    eor $12, s          ; $43
    mvp $1234, $5678    ; $44
    eor [$12]           ; $47
    phk                 ; $4b  push program bank register
    eor $123456         ; $4f
    eor ($12, s), y     ; $53
    mvn $1234, $5678    ; $54
    eor [$12], y        ; $57
    tcd                 ; $5b  transfer C to direct page register
    jml $123456         ; $5c
    eor $123456, x      ; $5f
    per LABEL           ; $62  push effective relative address
    adc $12, s          ; $63
    adc [$12]           ; $67
    rtl                 ; $6b  return long (fetches 24-bit address from stack)
    adc $123456         ; $6f
    adc ($12, s), y     ; $73
    adc [$12], y        ; $77
    tdc                 ; $7b  transfer direct page register to C
    adc $123456, x      ; $7f
LABEL:
    brl LABEL           ; $82  branch long (16-bit offset)
    sta $12, s          ; $83
    sta [$12]           ; $87
    phb                 ; $8b  push data bank register
    sta $123456         ; $8f
    sta ($12, s), y     ; $93
    sta [$12], y        ; $97
    txy                 ; $9b  transfer X to Y
    sta $123456, x      ; $9f
    lda $12, s          ; $a3
    lda [$12]           ; $a7
    plb                 ; $ab  pull data bank register
    lda $123456         ; $af
    lda ($12, s), y     ; $b3
    lda [$12], y        ; $b7
    tyx                 ; $bb  transfer Y to X
    lda $123456, x      ; $bf
    rep #$12            ; $c2  clear bits in status register
    cmp $12, s          ; $c3
    cmp [$12]           ; $c7
    wai                 ; $cb  wait for interrupt
    cmp $123456         ; $cf
    cmp ($12, s), y     ; $d3
    pei ($12)           ; $d4  push effective indirect address
    cmp [$12], y        ; $d7
    stp                 ; $db  wait for reset
    jmp [$1234]         ; $dc
    cmp $123456, x      ; $df
    sep #$12            ; $e2  set bits in status register
    sbc $12, s          ; $e3
    sbc [$12]           ; $e7
    xba                 ; $eb  exchange high and low bytes of accumulator
    sbc $123456         ; $ef
    sbc ($12, s), y     ; $f3
    pea $1234           ; $f4  push effective absolute address
    sbc [$12], y        ; $f7
    xce                 ; $fb  exchange Carry and Emulation bits
    jsr ($1234, x)      ; $fc
    sbc $123456, x      ; $ff
    .endscope

    .A16 ; akku 16 bit
    .I16 ; index registers 16 bit

    .scope
    cop $12             ; $02  coprocessor operation
    ora $12, s          ; $03
    ora [$12]           ; $07
    phd                 ; $0b  push direct page register
    ora $123456         ; $0f
    ora ($12, s), y     ; $13
    ora [$12], y        ; $17
    tcs                 ; $1b  transfer C to stack pointer
    ora $123456, x      ; $1f
    jsl $123456         ; $22
    and $12, s          ; $23
    and [$12]           ; $27
    pld                 ; $2b  pull direct page register
    and $123456         ; $2f
    and ($12, s), y     ; $33
    and [$12], y        ; $37
    tsc                 ; $3b  transfer stack pointer to C
    and $123456, x      ; $3f
    wdm $12             ; $42  (reserved for future expansion)
    eor $12, s          ; $43
    mvp $1234, $5678    ; $44
    eor [$12]           ; $47
    phk                 ; $4b  push program bank register
    eor $123456         ; $4f
    eor ($12, s), y     ; $53
    mvn $1234, $5678    ; $54
    eor [$12], y        ; $57
    tcd                 ; $5b  transfer C to direct page register
    jml $123456         ; $5c
    eor $123456, x      ; $5f
    per LABEL           ; $62  push effective relative address
    adc $12, s          ; $63
    adc [$12]           ; $67
    rtl                 ; $6b  return long (fetches 24-bit address from stack)
    adc $123456         ; $6f
    adc ($12, s), y     ; $73
    adc [$12], y        ; $77
    tdc                 ; $7b  transfer direct page register to C
    adc $123456, x      ; $7f
LABEL:
    brl LABEL           ; $82  branch long (16-bit offset)
    sta $12, s          ; $83
    sta [$12]           ; $87
    phb                 ; $8b  push data bank register
    sta $123456         ; $8f
    sta ($12, s), y     ; $93
    sta [$12], y        ; $97
    txy                 ; $9b  transfer X to Y
    sta $123456, x      ; $9f
    lda $12, s          ; $a3
    lda [$12]           ; $a7
    plb                 ; $ab  pull data bank register
    lda $123456         ; $af
    lda ($12, s), y     ; $b3
    lda [$12], y        ; $b7
    tyx                 ; $bb  transfer Y to X
    lda $123456, x      ; $bf
    rep #$12            ; $c2  clear bits in status register
    cmp $12, s          ; $c3
    cmp [$12]           ; $c7
    wai                 ; $cb  wait for interrupt
    cmp $123456         ; $cf
    cmp ($12, s), y     ; $d3
    pei ($12)           ; $d4  push effective indirect address
    cmp [$12], y        ; $d7
    stp                 ; $db  wait for reset
    jmp [$1234]         ; $dc
    cmp $123456, x      ; $df
    sep #$12            ; $e2  set bits in status register
    sbc $12, s          ; $e3
    sbc [$12]           ; $e7
    xba                 ; $eb  exchange high and low bytes of accumulator
    sbc $123456         ; $ef
    sbc ($12, s), y     ; $f3
    pea $1234           ; $f4  push effective absolute address
    sbc [$12], y        ; $f7
    xce                 ; $fb  exchange Carry and Emulation bits
    jsr ($1234, x)      ; $fc
    sbc $123456, x      ; $ff
    .endscope

.endif

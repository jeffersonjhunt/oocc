; Opcodes with implied A addressing

; Literals, alignments and padding for friendly hex dumps
.align $40

.setcpu "6502"
.literal "6502"
.align $10

    asl
    asl     a
    lsr
    lsr     a
    rol
    rol     a
    ror
    ror     a

.align $40

.setcpu "65C02"
.literal "65C02"
.align $10

    asl
    asl     a
    lsr
    lsr     a
    rol
    rol     a
    ror
    ror     a
    dec
    dec     a
    dea
    inc
    inc     a
    ina

.align $40

.setcpu "65816"
.literal "65816"
.align $10
.a16
.i16

    asl
    asl     a
    lsr
    lsr     a
    rol
    rol     a
    ror
    ror     a
    dec
    dec     a
    dea
    inc
    inc     a
    ina

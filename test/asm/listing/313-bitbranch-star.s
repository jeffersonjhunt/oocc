; '*' in the operands of bit branch instructions
; must refer to the start of the instruction, like for all other
; instructions. Branch offsets are relative to the end of the instruction.

.setcpu "w65c02"
        bbr0    $12, *          ; 0F 12 FD  (branch to itself)
        bbs7    $34, *+3        ; FF 34 00  (branch to next instruction)
        bbr3    $56, *+130      ; 3F 56 7F  (largest forward offset)
L0:     bbs1    $78, L0         ; 9F 78 FD  (same, with a label)


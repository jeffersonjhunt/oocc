; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; run816's host I/O self-test (oocc C1(e2), spec/run816-hostio.md): a hand-written 65816 program, no library,
; that makes one mailbox request of each kind and checks run816's answer. Run as "run816 hostio.bin arg1" with
; "xy" on stdin, it prints "mailbox: ok" to stdout through the mailbox and returns 42; a check that fails returns
; its number instead. Its names and messages are in bank 1 and its buffer in bank 3, so the 24-bit addresses
; are used whole.

        .p816
        .smart  -

MBOX    = $0FFF00
BUF     = $030000               ; RAM outside the image

; REQUEST op, fd, buf, n: the fields, then go, last; wait until run816 clears it
.macro  REQUEST op_, fd_, buf_, n_
        .local  wait
        sep     #$20
        .a8
        lda     #op_
        sta     f:MBOX+1
        lda     #^(buf_)
        sta     f:MBOX+6
        rep     #$20
        .a16
        lda     #fd_
        sta     f:MBOX+2
        lda     #.loword(buf_)
        sta     f:MBOX+4
        lda     #n_
        sta     f:MBOX+10
        lda     #0
        sta     f:MBOX+12
        sta     f:MBOX+14
        sep     #$20
        .a8
        lda     #1
        sta     f:MBOX
wait:   lda     f:MBOX
        bne     wait
        rep     #$20
        .a16
.endmacro

; FAILED err, code: unless the result is -1 with that err, return code
.macro  FAILED  err_, code_
        .local  bad, good
        lda     f:MBOX+16
        and     f:MBOX+18
        cmp     #$FFFF
        bne     bad
        lda     f:MBOX+20
        cmp     #err_
        beq     good
bad:    lda     #code_
        rtl
good:
.endmacro

        .segment "CODE"
        .a16
        .i16
entry:
        ; 1: write to stdout, 12 bytes
        REQUEST 1, 1, message, 12
        lda     f:MBOX+16
        cmp     #12
        beq     :+
        lda     #1
        rtl
:
        ; 2, 3: read stdin into bank 3: "xy", then the end
        REQUEST 2, 0, BUF, 16
        lda     f:MBOX+16
        cmp     #2
        beq     :+
        lda     #2
        rtl
:       lda     f:BUF
        cmp     #'x' | ('y' << 8)
        beq     :+
        lda     #3
        rtl
:
        ; 4: an unknown op: EINVAL (22)
        REQUEST 99, 0, 0, 0
        FAILED  22, 4
        ; 5: close a handle not open: EBADF (9)
        REQUEST 4, 9, 0, 0
        FAILED  9, 5
        ; 6: open a file that isn't there, to read (mode 8): ENOENT (2)
        REQUEST 3, 8, missing, 0
        FAILED  2, 6
        ; 7: the time: after 2021 ($60000000)
        REQUEST 8, 0, 0, 0
        lda     f:MBOX+18
        cmp     #$6000
        bcs     :+
        lda     #7
        rtl
:
        ; 8: write to stdin: EBADF
        REQUEST 1, 0, message, 1
        FAILED  9, 8
        ; 9: the arguments: argv[0] and "arg1"
        REQUEST 9, 0, BUF+$100, 64
        lda     f:MBOX+16
        cmp     #2
        beq     :+
        lda     #9
        rtl
:
        lda     #42
        rtl

        .segment "RODATA"
message:
        .byte   "mailbox: ok", 10
missing:
        .byte   "no/such/file", 0

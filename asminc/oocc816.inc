; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc: the native 65816 calling convention's direct page (spec/abi-65816.md, section 5), for assembly that
; calls C or is called by it. Every name is an offset from D: reach them through the direct page only.

r0      = $00           ; scratch, 32 bits: may change across a call
r1      = $04           ; scratch
r2      = $08           ; scratch
r3      = $0C           ; scratch
r4      = $10           ; callee-saved: kept by any code that changes it
r5      = $14           ; callee-saved
r6      = $18           ; callee-saved
r7      = $1C           ; callee-saved
; $20-$21: ssp, SMALL's software stack pointer if it is built; reserved in MEDIUM and LARGE.
rq      = $22           ; oocc#123: the long long primary, 64 bits ($22-$29), low word first: scratch
; $2A-$35: LARGE under OODOS (1.15): the C library's state for each thread (spec/abi-65816.md section 5).
; $36-$3F: reserved for later versions of the convention; nothing may use them.
N816_DPSIZE = $40       ; the bytes a context's direct page gives the compiler

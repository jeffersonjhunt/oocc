; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc#293: the NorthBridge's multiply and divide unit, as oo-2's backplane/bios/backplane.inc names it (hw/design.md,
; "Revision 7: the multiplier and divider"): its block at NB + $100, one copy for each CPU at the same address, reached
; here by long addressing. Little-endian; writing B's high byte at the width ($111, $113 or $117) starts an
; operation, with MDCTL and A as they are then; a result read before it is ready waits (RDY). The unit is unsigned.

NB              = $F8D000       ; the north bridge's registers
NB_ID           = NB + $7F      ; $D7 from revision 7, the unit's
NB_MDA          = NB + $100     ; operand A, 128 bits: a multiply's low N, a divide's dividend its low 2N
NB_MDB          = NB + $110     ; operand B, 64 bits: its low N
NB_MDP          = NB + $120     ; the product, 2N bits
NB_MDQ          = NB + $120     ; the quotient, N bits
NB_MDREM        = NB + $128     ; the remainder, N bits
NB_MDCTL        = NB + $130     ; bits 1-0 WIDTH, bit 7 DIV
NB_MDST         = NB + $131     ; bit 0 DZ, bit 1 OVF

NB_MD_W16       = $00           ; MDCTL's WIDTH: N = 16
NB_MD_W32       = $01           ; 32
NB_MD_W64       = $02           ; 64
NB_MD_MUL       = $00           ; DIV 0: a multiply
NB_MD_DIV       = $80           ; DIV 1: a divide

; The helpers' macros' operations
MD_MUL          = 0
MD_DIV          = 1
MD_MOD          = 2

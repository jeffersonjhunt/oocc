; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc 1.5: <far.h>'s _fstrrchr() for SMALL and MEDIUM (spec/abi-65816.md 9.10): LARGE's strrchr()
; (string/strrchr.s since 1.9), which takes 24-bit pointers, under its far name and with no model's marker, so that it
; links in any model.

__OOCC_LARGE__ = 1
__OOCC_FAR__ = 1
        .include "../string/strrchr.s"

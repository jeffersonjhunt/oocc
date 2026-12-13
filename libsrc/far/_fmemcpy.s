; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc 1.5: <far.h>'s _fmemcpy() for SMALL and MEDIUM (spec/abi-65816.md 9.10): LARGE's memcpy()
; (string/memcpy.s), which takes 24-bit pointers, under its far name and with no model's marker, so that it links in
; any model.

__OOCC_LARGE__ = 1
__OOCC_FAR__ = 1
        .include "../string/memcpy.s"

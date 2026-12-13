; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc 1.5: <far.h>'s _fmemcmp() in LARGE (spec/abi-65816.md 9.10), where every pointer is far: memcmp() itself.

        .import _memcmp
        .export __fmemcmp := _memcmp

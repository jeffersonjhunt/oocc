; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc 1.5: <far.h>'s _fstrcpy() in LARGE (spec/abi-65816.md 9.10), where every pointer is far: strcpy() itself.

        .import _strcpy
        .export __fstrcpy := _strcpy

; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc: MEDIUM's marker for an image with no crt0, in lib/oocc-free-medium.lib, as model.s is LARGE's in
; lib/oocc-free-large.lib (assembled as libwrk/oocc-free-medium/model.o, so that both libraries name the member
; alike). Every MEDIUM object imports __oocc_model_medium, and 1.0's small-model objects __oocc_model_small, its
; alias (spec/abi-65816.md 9.1), which MEDIUM's crt0 exports; an image entered by its own code links this module
; from the library instead. It holds no code and no data: only the marker and its alias.

        .export __oocc_model_medium : absolute = 1      ; MEDIUM's marker (spec/abi-65816.md 9.1)
        .export __oocc_model_small : absolute = 1       ; and its alias, which 1.0's small-model objects import

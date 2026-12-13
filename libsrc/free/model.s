; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc: the model's marker for an image with no crt0 (plans/oodos-kernel-asks.md, ask 1), in the freestanding
; libraries: lib/oocc-free-large.lib (assembled with __OOCC_LARGE__ defined) and lib/oocc-free-medium.lib. Every
; object imports its model's marker (spec/abi-65816.md 9.1), which a crt0 exports; an image entered by its own code
; (OODOS's OOFS.BIN) links this module from the library instead. It holds no code and no data: only the marker.

.ifdef __OOCC_LARGE__
        .export __oocc_model_large : absolute = 1       ; the large data model's (spec/abi-65816.md 9.1)
.else
        .export __oocc_model_medium : absolute = 1      ; MEDIUM's marker (spec/abi-65816.md 9.1)
        .export __oocc_model_small : absolute = 1       ; and its alias, which 1.0's small-model objects import
.endif

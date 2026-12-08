; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc: the large data model's mark for an image with no crt0 (plans/oodos-kernel-asks.md, ask 1), in
; lib/native816-free-large.lib. Every large-model object imports __oocc_model_large (spec/abi-65816.md 9.1), which
; a crt0 exports; an image entered by its own code (OODOS's OOFS.BIN) links this module from the library instead.
; It holds no code and no data: only the mark.

        .export __oocc_model_large : absolute = 1       ; the large data model's (spec/abi-65816.md 9.1)

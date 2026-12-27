; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc 2.0, step A (oocc#183): the Objective-C records' layout, as a symbol. Every module that writes the runtime's
; records (spec/abi-65816.md section 14) imports __objc_abi_3 (.forceimport), so a module written for another layout
; fails to link, naming the symbol, rather than run on records the runtime reads wrong. The number changes only if a
; record changes in a way a reader can't tell from its size; records that only grow at their ends keep it. 3 since
; oocc#188: a root's metaclass's super_class is the root class, where it was 0.

        .export __objc_abi_3: absolute

__objc_abi_3    = 3

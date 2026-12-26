; oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
; oocc#216 (design D5): the compiler writes ".forceimport __ooclib_print_ll" for a long long passed to a variadic or
; unprototyped function, and "__ooclib_scan_ll" for a pointer to one, whatever the function, so that a hosted
; program's printf and scanf link their 64-bit conversions (libsrc/stdlib/printll.s, scanll.s). The freestanding
; libraries have no printf or scanf: these meet the imports, so that such a call links there too. No code, no data.

        .export __ooclib_print_ll : absolute = 0
        .export __ooclib_scan_ll : absolute = 0

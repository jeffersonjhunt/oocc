/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc 2.0's groundwork (oocc#117; oocc#184): sel_getName, a selector's name:
** ld65's, from its table (seltab.s), or for one made at run time,
** sel_registerName's (selreg.c), through _objc_selextra, which selreg.c sets
** when it makes one (so a program that makes none doesn't link it).
*/

#include <objc/objc.h>

const char __far * const __far *_objc_seltab (void);
extern const char _OBJC_SELCOUNT__[];

/* selreg.c's names, once it has made a selector; 0 until then */
const char __far *(*_objc_selextra) (SEL sel);



const char __far *sel_getName (SEL sel)
/* The selector's name; 0 for a number that is none */
{
    if (sel != 0 && (sel & 7) == 0 && sel / 8 <= (unsigned) (unsigned long) _OBJC_SELCOUNT__) {
        return _objc_seltab ()[sel / 4];     /* 4-byte pointers, at the selector's byte offset */
    }
    return _objc_selextra != 0 ? _objc_selextra (sel) : 0;
}

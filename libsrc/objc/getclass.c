/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc 2.0's groundwork (oocc#118): objc_getClass, a class by its name, from
** ld65's table of classes (.CONDES type 5, classtab.s), read where it lies
** (doc/design/objc-message-send.md section 4).
*/

#include <objc/objc.h>

Class const __far *_objc_classtab (void);
extern const char _OBJC_CLASSCOUNT__[];



Class objc_getClass (const char __far *name)
/* The class named name; Nil if there is none */
{
    Class const __far *t = _objc_classtab ();
    const char __far *a;
    const char __far *b;
    unsigned n;

    for (n = (unsigned) (unsigned long) _OBJC_CLASSCOUNT__; n != 0; --n, ++t) {
        for (a = (*t)->name, b = name; *a == *b; ++a, ++b) {
            if (*a == '\0') {
                return *t;
            }
        }
    }
    return Nil;
}

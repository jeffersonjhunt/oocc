/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc 2.0, step B (oocc#184): class_getInstanceMethod, and the runtime's
** method search under it, _objc_getmethod, which the messenger's miss
** (lookup.c) calls directly (oocc#209): at each class from cls up, its
** categories' methods first (their class methods for a metaclass, which shares
** its class's state), then its own. A class's own list is searched in the
** loop, with no call; its categories' only if it has any, as oocc 1.12.0's
** miss searched.
*/

#include <objc/objc.h>

Method _objc_getmethod (Class cls, SEL sel);



static Method catsearch (const struct objc_category __far *c, int meta, SEL sel)
/* sel's entry in a class's categories' lists, c the first: their class methods
** for a metaclass (meta), else their instance methods; or 0
*/
{
    Method m;
    unsigned n;

    for (; c != 0; c = c->state->next) {
        if (meta) {
            m = c->class_methods;
            n = c->class_method_count;
        } else {
            m = c->methods;
            n = c->method_count;
        }
        for (; n != 0; --n, ++m) {
            if (m->sel == sel) {
                return m;
            }
        }
    }
    return 0;
}



Method _objc_getmethod (Class cls, SEL sel)
/* The method for sel an object of cls has, or 0: the search itself */
{
    const struct objc_category __far *c;
    struct objc_class_state __far *st;
    Method m;
    unsigned n;

    for (; cls != Nil; cls = cls->super_class) {
        st = cls->state;
        if ((c = st->categories) != 0 && (m = catsearch (c, st->cls != cls, sel)) != 0) {
            return m;
        }
        m = cls->methods;
        for (n = cls->method_count; n != 0; --n, ++m) {
            if (m->sel == sel) {
                return m;
            }
        }
    }
    return 0;
}



Method class_getInstanceMethod (Class cls, SEL sel)
/* The method for sel an object of cls has, or 0 */
{
    return _objc_getmethod (cls, sel);
}

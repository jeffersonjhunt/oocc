/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc 2.0, step B (oocc#184): class_getInstanceMethod, the search a send
** makes (lookup.c, the messenger's miss): at each class from cls up, its
** categories' methods first (their class methods for a metaclass, which shares
** its class's state), then its own.
*/

#include <objc/objc.h>



static Method search (Method m, unsigned n, SEL sel)
/* sel's entry in the method list m, of n; or 0 */
{
    for (; n != 0; --n, ++m) {
        if (m->sel == sel) {
            return m;
        }
    }
    return 0;
}



Method class_getInstanceMethod (Class cls, SEL sel)
/* The method for sel an object of cls has, or 0 */
{
    const struct objc_category __far *c;
    struct objc_class_state __far *st;
    Method m;

    for (; cls != Nil; cls = cls->super_class) {
        st = cls->state;
        for (c = st->categories; c != 0; c = c->state->next) {
            m = st->cls == cls ? search (c->methods, c->method_count, sel) :
                                 search (c->class_methods, c->class_method_count, sel);
            if (m != 0) {
                return m;
            }
        }
        if ((m = search (cls->methods, cls->method_count, sel)) != 0) {
            return m;
        }
    }
    return 0;
}

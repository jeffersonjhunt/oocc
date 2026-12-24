/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc 2.0, step A (oocc#183): +load. Before main(), once the categories are
** linked (lookup.c's _objc_link, the runtime's constructor, cattab.s), each
** class that has a +load of its own is sent it, a superclass before its
** subclasses, from ld65's table of classes (.CONDES type 5, classtab.s); then
** each category that has one, from the table of categories (type 6). A
** class's own is in its metaclass's method list: one inherited, or a
** category's, isn't sent for it, and a category's is sent apart. +load is
** called through its address, not sent through the messenger, so it doesn't
** send +initialize; a send made in +load does, as any send.
*/

#include <objc/objc.h>

OBJC_SELECTOR (load);

Class const __far *_objc_classtab (void);
extern const char _OBJC_CLASSCOUNT__[];
const struct objc_category __far * const __far *_objc_cattab (void);
extern const char _OBJC_CATCOUNT__[];



static IMP own (const struct objc_method __far *m, unsigned n)
/* +load in the method list m, of n entries, or 0 */
{
    for (; n != 0; --n, ++m) {
        if (m->sel == OBJC_SEL (load)) {
            return m->imp;
        }
    }
    return 0;
}



static void load (Class cls)
/* Send cls its own +load, if it hasn't had it: its superclass's first */
{
    struct objc_class_state __far *st = cls->state;
    IMP imp;

    if (st->flags & OBJC_LOADED) {
        return;
    }
    st->flags |= OBJC_LOADED;
    if (cls->super_class != Nil) {
        load (cls->super_class);
    }
    imp = own (cls->isa->methods, cls->isa->method_count);
    if (imp != 0) {
        ((void (*) (Class, SEL)) imp) (cls, OBJC_SEL (load));
    }
}



void _objc_sendload (void)
/* Every class's +load, then every category's */
{
    Class const __far *t = _objc_classtab ();
    const struct objc_category __far * const __far *c = _objc_cattab ();
    unsigned n;
    IMP imp;

    for (n = (unsigned) (unsigned long) _OBJC_CLASSCOUNT__; n != 0; --n, ++t) {
        load (*t);
    }
    for (n = (unsigned) (unsigned long) _OBJC_CATCOUNT__; n != 0; --n, ++c) {
        imp = own ((*c)->class_methods, (*c)->class_method_count);
        if (imp != 0) {
            ((void (*) (Class, SEL)) imp) ((*c)->cls, OBJC_SEL (load));
        }
    }
}

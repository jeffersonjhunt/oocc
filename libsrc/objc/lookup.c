/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc 2.0's groundwork (oocc#117): the messenger's miss (msgsend.s), written
** from doc/design/objc-message-send.md (section 3). _objc_lookup finds a
** method by its selector in a class's method list, then its superclass's and
** up, writes the cache entry the messenger probed, and returns the method. The
** first send to a class sends it +initialize first, its superclass's before
** it; until then no entry for it is written. A method not found is
** _objc_forward's, which says so and stops the program.
*/

#include <stdio.h>
#include <stdlib.h>
#include <objc/objc.h>

/* A cache entry (cache.s): the selector last written, so that an entry part
** written never matches
*/
struct objc_cache_entry {
    SEL                 sel;
    unsigned            cls;            /* the class's low word */
    unsigned char       imp[3];         /* the method's address less 1, low byte first */
    unsigned char       pad;
};
extern struct objc_cache_entry _objc_cache[];

OBJC_SELECTOR (initialize);

void _objc_forward (id self, SEL sel);



static IMP find (Class cls, SEL sel)
/* The method for sel, from cls up, or 0 */
{
    const struct objc_method __far *m;
    unsigned n;

    for (; cls != Nil; cls = cls->super_class) {
        m = cls->methods;
        for (n = cls->method_count; n != 0; --n, ++m) {
            if (m->sel == sel) {
                return m->imp;
            }
        }
    }
    return 0;
}



static void initialize (Class cls)
/* Send cls +initialize, if it hasn't had it: its superclass first */
{
    struct objc_class_state __far *st = cls->state;
    IMP imp;

    if (st->flags & OBJC_INITIALIZED) {
        return;
    }
    st->flags |= OBJC_INITIALIZED;
    if (cls->super_class != Nil) {
        initialize (cls->super_class);
    }
    imp = find (cls->isa, OBJC_SEL (initialize));
    if (imp != 0) {
        ((void (*) (Class, SEL)) imp) (cls, OBJC_SEL (initialize));
    }
}



IMP _objc_lookup (Class cls, SEL sel, unsigned entry)
/* The messenger's miss: the method for sel in cls (a class or a metaclass),
** written to the cache entry at offset entry; _objc_forward if there is none
*/
{
    struct objc_cache_entry *e;
    unsigned long a;
    unsigned lo;
    IMP imp;

    initialize (cls->state->cls);
    imp = find (cls, sel);
    if (imp == 0) {
        return (IMP) _objc_forward;
    }
    a = (unsigned long) imp;
    lo = (unsigned) a - 1;
    e = (struct objc_cache_entry *) ((char *) _objc_cache + entry);
    e->sel = 0;
    e->cls = (unsigned) (unsigned long) cls;
    e->imp[0] = (unsigned char) lo;
    e->imp[1] = (unsigned char) (lo >> 8);
    e->imp[2] = (unsigned char) (a >> 16);
    e->sel = sel;
    return imp;
}



static void putfar (const char __far *s)
/* Write a far string to stderr */
{
    while (*s != '\0') {
        fputc (*s++, stderr);
    }
}



void _objc_forward (id self, SEL sel)
/* A method that isn't there: say which, and stop */
{
    fputs ("objc: ", stderr);
    putfar (self->isa->name);
    fputs (" doesn't respond to ", stderr);
    putfar (sel_getName (sel));
    fputc ('\n', stderr);
    abort ();
}

/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc 2.0's groundwork (oocc#117): the messenger's miss (msgsend.s), written
** from doc/design/objc-message-send.md (sections 3 and 4). _objc_lookup finds
** a method by its selector in a class's categories' method lists, then its own,
** then its superclass's in the same way and up, writes the cache entry the
** messenger probed, and returns the method. A metaclass's are its class's
** categories' class methods. _objc_link, a constructor (cattab.s), links each
** category into its class's state record before main(), then has +load sent
** (load.c). The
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

/* +load, to each class and category that has one (load.c) */
void _objc_sendload (void);



/* ld65's table of categories (.CONDES type 6): its address, from cattab.s, and
** its count, an absolute symbol's value
*/
const struct objc_category __far * const __far *_objc_cattab (void);
extern const char _OBJC_CATCOUNT__[];



void _objc_link (void)
/* Before main() (cattab.s's constructor): put each category at the head of its
** class's list; then send +load
*/
{
    const struct objc_category __far * const __far *t = _objc_cattab ();
    const struct objc_category __far *c;
    struct objc_class_state __far *st;
    unsigned n;

    for (n = (unsigned) (unsigned long) _OBJC_CATCOUNT__; n != 0; --n, ++t) {
        c = *t;
        st = c->cls->state;
        c->state->next = st->categories;
        st->categories = c;
    }
    _objc_sendload ();
}



static IMP catsearch (const struct objc_category __far *c, int meta, SEL sel)
/* The method for sel in a class's categories, c the first: their class
** methods for a metaclass (meta), else their instance methods; or 0
*/
{
    const struct objc_method __far *m;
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
                return m->imp;
            }
        }
    }
    return 0;
}



static IMP find (Class cls, SEL sel)
/* The method for sel, from cls up, or 0: at each class, its categories' first */
{
    const struct objc_method __far *m;
    const struct objc_category __far *c;
    struct objc_class_state __far *st;
    unsigned n;
    IMP imp;

    for (; cls != Nil; cls = cls->super_class) {
        st = cls->state;
        if ((c = st->categories) != 0 && (imp = catsearch (c, st->cls != cls, sel)) != 0) {
            return imp;
        }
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

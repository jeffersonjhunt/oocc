/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc 2.0's groundwork (oocc#117): the messenger's miss (msgsend.s), written
** from doc/design/objc-message-send.md (sections 3 and 4). _objc_lookup finds
** a method by its selector (_objc_getmethod, getmethod.c, the search under
** class_getInstanceMethod, called directly (oocc#209): a class's categories'
** method lists, then its own, then its superclass's in the same way and up; a
** metaclass's are its class's categories' class methods),
** writes the cache entry the messenger probed, and returns the method.
** _objc_link, a constructor (cattab.s), links each category into its class's
** state record before main(), then has +load sent (load.c). The first send to
** a class sends it +initialize first, its superclass's before it; until then
** no entry for it is written. A method not found is _objc_forward's
** (oocc#184), which sends doesNotRecognizeSelector: if the receiver's class
** has it, then says so and stops the program.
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
OBJC_SELECTOR (doesNotRecognizeSelector_C);

void _objc_forward (id self, SEL sel);
void _objc_forward_stk (unsigned long ret, id self, SEL sel);
void _objc_initialize (Class cls);
Method _objc_getmethod (Class cls, SEL sel);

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



void _objc_initialize (Class cls)
/* Send cls +initialize, if it hasn't had it: its superclass first */
{
    struct objc_class_state __far *st = cls->state;
    Method m;

    if (st->flags & OBJC_INITIALIZED) {
        return;
    }
    st->flags |= OBJC_INITIALIZED;
    if (cls->super_class != Nil) {
        _objc_initialize (cls->super_class);
    }
    m = _objc_getmethod (cls->isa, OBJC_SEL (initialize));
    if (m != 0) {
        ((void (*) (Class, SEL)) m->imp) (cls, OBJC_SEL (initialize));
    }
}



IMP _objc_lookup (Class cls, SEL sel, unsigned entry)
/* The messenger's miss: the method for sel in cls (a class or a metaclass),
** written to the cache entry at offset entry; if there is none, _objc_forward,
** or _objc_forward_stk for a _stk entry's send (entry's bit 15 set)
*/
{
    struct objc_cache_entry *e;
    unsigned long a;
    unsigned lo;
    Method m;
    IMP imp;

    _objc_initialize (cls->state->cls);
    m = _objc_getmethod (cls, sel);
    if (m == 0) {
        return (entry & 0x8000) != 0 ? (IMP) _objc_forward_stk : (IMP) _objc_forward;
    }
    imp = m->imp;
    a = (unsigned long) imp;
    lo = (unsigned) a - 1;
    e = (struct objc_cache_entry *) ((char *) _objc_cache + (entry & 0x7FFF));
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
/* A method that isn't there (sent by __objc_msgSend or __objc_msgSendSuper, or
** called through objc_msg_lookup's or class_getMethodImplementation's IMP):
** send self doesNotRecognizeSelector: if its class has it; if it hasn't, or
** that returns, say which method, and stop
*/
{
    Method m = class_getInstanceMethod (self->isa, OBJC_SEL (doesNotRecognizeSelector_C));

    if (m != 0) {
        ((void (*) (id, SEL, SEL)) m->imp) (self, OBJC_SEL (doesNotRecognizeSelector_C), sel);
    }
    fputs ("objc: ", stderr);
    putfar (self->isa->name);
    fputs (" doesn't respond to ", stderr);
    putfar (sel_getName (sel));
    fputc ('\n', stderr);
    abort ();
}



void _objc_forward_stk (unsigned long ret, id self, SEL sel)
/* The same, sent by a _stk entry: the hidden address (or 0) in A and X first */
{
    (void) ret;
    _objc_forward (self, sel);
}

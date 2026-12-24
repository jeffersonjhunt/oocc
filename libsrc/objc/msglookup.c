/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc 2.0, step B (oocc#184): objc_msg_lookup, a send from C (performSelector:).
** The method a send would run, through the cache as the messenger finds it
** (msgsend.s), or the messenger's miss (lookup.c), which sends +initialize,
** fills the entry, and gives _objc_forward for a method not there.
*/

#include <objc/objc.h>

/* The cache (cache.s): 8-byte entries, its mask an absolute symbol's value */
struct objc_cache_entry {
    SEL                 sel;
    unsigned            cls;            /* the class's low word */
    unsigned char       imp[3];         /* the method's address less 1, low byte first */
    unsigned char       pad;
};
extern struct objc_cache_entry _objc_cache[];
extern const char _objc_cache_mask[];

IMP _objc_lookup (Class cls, SEL sel, unsigned entry);



static long nilmethod (void)
/* nil's method: 0 (A and X), for any result a pointer or an integer */
{
    return 0;
}



IMP objc_msg_lookup (id self, SEL sel)
/* The method a send of sel to self runs */
{
    Class cls;
    unsigned entry;
    const struct objc_cache_entry *e;

    if (self == nil) {
        return (IMP) nilmethod;
    }
    cls = self->isa;
    entry = ((unsigned) (unsigned long) cls ^ sel) & (unsigned) (unsigned long) _objc_cache_mask;
    e = (const struct objc_cache_entry *) ((const char *) _objc_cache + entry);
    if (e->sel == sel && e->cls == (unsigned) (unsigned long) cls) {
        return (IMP) ((unsigned long) e->imp[2] << 16 |
                      (unsigned) (((unsigned) e->imp[1] << 8 | e->imp[0]) + 1));    /* within the bank, as RTL */
    }
    return _objc_lookup (cls, sel, entry);
}

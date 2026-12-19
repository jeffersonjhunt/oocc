/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0's groundwork (oocc#117): the Objective-C messenger (libsrc/objc/, spec/abi-65816.md section 14) and
** ld65's selectors, in a program. objc.s, linked with it, holds the classes, Base and Sub (Sub's superclass), their
** method lists naming ld65's selectors from the assembler's side, and the sends C can't write. Each send's result is
** what C works out for the method it should reach: a miss, then the same send cached; a method overridden and one
** inherited; +initialize sent once a class, Sub's inherited from Base; class methods; super sends; a struct result
** and a variadic method through the _stk entry; a nil receiver. A cache entry of another class, and one of another
** selector, copied into the entry a send probes, must not be taken for it; and a selector's name comes from ld65's
** table. Each check returns its own number; all pass: 0. expect: 0 */

#include <stdarg.h>
#include <objc/objc.h>

struct pt {
    int x, y, z;
};

extern const struct objc_class Base, BaseMeta, Sub, SubMeta;

/* The sends, each entry by the prototype of the methods it reaches here */
int _objc_msgSend (id self, SEL sel, int x);
struct pt send_point (id self, SEL sel, int k);
int send_sum (id self, SEL sel, int n, ...);
int super_add (id self, SEL sel, int x);
struct pt super_point (id self, SEL sel, int k);

OBJC_SELECTOR (add_C);
OBJC_SELECTOR (kind_C);
OBJC_SELECTOR (count_C);
OBJC_SELECTOR (twice_C);
OBJC_SELECTOR (point_C);
OBJC_SELECTOR (sum_C);

/* The cache (libsrc/objc/cache.s): 8-byte entries, its mask an absolute symbol's value */
extern unsigned char _objc_cache[];
extern const char _objc_cache_mask[];

static struct objc_object base_obj, sub_obj;
static int inits;
static id last;

/* Base's methods */
int base_add (id self, SEL sel, int x) { return x + 1; }
int base_kind (id self, SEL sel, int x) { return 10 + x; }
struct pt base_point (id self, SEL sel, int k)
{
    struct pt p;

    p.x = k;
    p.y = 2 * k;
    p.z = 3 * k;
    return p;
}
int base_sum (id self, SEL sel, int n, ...)
{
    va_list ap;
    int s = 0;

    va_start (ap, n);
    while (n-- > 0) {
        s += va_arg (ap, int);
    }
    va_end (ap);
    return s;
}
/* Base's class methods */
void base_initialize (id self, SEL sel)
{
    ++inits;
    last = self;
}
int base_count (id self, SEL sel, int x) { return inits + x; }

/* Sub's */
int sub_add (id self, SEL sel, int x) { return x + 100; }
int sub_twice (id self, SEL sel, int x) { return 2 * super_add (self, OBJC_SEL (add_C), x); }
struct pt sub_point (id self, SEL sel, int k)
{
    struct pt p = super_point (self, sel, k);

    p.x += 1;
    return p;
}

static unsigned entry (Class cls, SEL sel)
/* The offset of the cache entry a send of sel to an object of cls probes */
{
    return ((unsigned) (unsigned long) cls ^ sel) & (unsigned) (unsigned long) _objc_cache_mask;
}

static void copyentry (unsigned to, unsigned from)
{
    unsigned i;

    for (i = 0; i < 8; ++i) {
        _objc_cache[to + i] = _objc_cache[from + i];
    }
}

int main (void)
{
    static const char add[] = "add:";
    const char __far *name;
    id b, s, B, S;
    struct pt p;
    unsigned i;

    base_obj.isa = &Base;
    sub_obj.isa = &Sub;
    b = &base_obj;
    s = &sub_obj;
    B = (id) &Base;
    S = (id) &Sub;

    if (inits != 0) return 1;
    if (_objc_msgSend (b, OBJC_SEL (add_C), 1) != 2) return 2;          /* a miss, after +initialize */
    if (inits != 1 || last != B) return 3;
    if (_objc_msgSend (b, OBJC_SEL (add_C), 1) != 2) return 4;          /* cached */
    if (_objc_msgSend (s, OBJC_SEL (add_C), 1) != 101) return 5;        /* overridden */
    if (inits != 2 || last != S) return 6;                              /* Base's +initialize, for Sub */
    if (_objc_msgSend (s, OBJC_SEL (kind_C), 2) != 12) return 7;        /* inherited */
    if (_objc_msgSend (s, OBJC_SEL (kind_C), 2) != 12) return 8;
    if (_objc_msgSend (B, OBJC_SEL (count_C), 5) != 7) return 9;        /* a class method */
    if (_objc_msgSend (S, OBJC_SEL (count_C), 5) != 7) return 10;       /* inherited, from the metaclass */
    if (inits != 2) return 11;

    _objc_flush ();
    if (_objc_msgSend (s, OBJC_SEL (twice_C), 4) != 10) return 12;      /* a super send, missed */
    if (_objc_msgSend (s, OBJC_SEL (twice_C), 4) != 10) return 13;      /* and cached */
    p = send_point (s, OBJC_SEL (point_C), 3);                          /* _stk, and a super send by _stk */
    if (p.x != 4 || p.y != 6 || p.z != 9) return 14;
    p = send_point (s, OBJC_SEL (point_C), 5);
    if (p.x != 6 || p.y != 10 || p.z != 15) return 15;
    p = send_point (b, OBJC_SEL (point_C), 2);
    if (p.x != 2 || p.y != 4 || p.z != 6) return 16;
    if (send_sum (b, OBJC_SEL (sum_C), 3, 100, 20, 3) != 123) return 17; /* variadic, by _stk */
    if (send_sum (s, OBJC_SEL (sum_C), 2, 7, 8) != 15) return 18;
    if (_objc_msgSend (nil, OBJC_SEL (add_C), 1) != 0) return 19;       /* nil */

    /* Base's entry for add: in the entry Sub's add: probes: a class's entry isn't another's */
    if (_objc_msgSend (b, OBJC_SEL (add_C), 1) != 2) return 20;
    if (entry (&Base, OBJC_SEL (add_C)) != entry (&Sub, OBJC_SEL (add_C))) {
        copyentry (entry (&Sub, OBJC_SEL (add_C)), entry (&Base, OBJC_SEL (add_C)));
    }
    if (_objc_msgSend (s, OBJC_SEL (add_C), 1) != 101) return 21;
    /* and in the entry Base's kind: probes: a selector's entry isn't another's */
    if (_objc_msgSend (b, OBJC_SEL (add_C), 1) != 2) return 22;
    if (entry (&Base, OBJC_SEL (add_C)) != entry (&Base, OBJC_SEL (kind_C))) {
        copyentry (entry (&Base, OBJC_SEL (kind_C)), entry (&Base, OBJC_SEL (add_C)));
    }
    if (_objc_msgSend (b, OBJC_SEL (kind_C), 1) != 11) return 23;

    /* The selector's name, from ld65's table */
    name = sel_getName (OBJC_SEL (add_C));
    for (i = 0; i < sizeof add; ++i) {
        if (name[i] != add[i]) return 24;
    }
    return 0;
}

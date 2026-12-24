/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0's groundwork (oocc#118): main.c's test, its second module: Sub's methods (Sub, a subclass of main.c's
** Base) and those of a category of Base, Extra, which adds triple: and +version: and replaces Base's kind:; and
** (oocc#183) the +load of each. Their records are subclass.s's. */

#include "objctest.h"

int sub_add (id self, SEL sel, int x) { (void) self; (void) sel; return x + 100; }
int sub_twice (id self, SEL sel, int x) { (void) sel; return 2 * super_add (self, OBJC_SEL (add_C), x); }
struct pt sub_point (id self, SEL sel, int k)
{
    struct pt p = super_point (self, sel, k);

    p.x += 1;
    return p;
}

int extra_kind (id self, SEL sel, int x) { (void) self; (void) sel; return 20 + x; }
int extra_triple (id self, SEL sel, int x) { (void) self; (void) sel; return 3 * x; }
int extra_version (id self, SEL sel, int x) { (void) self; (void) sel; return 7 + x; }

void sub_load (id self, SEL sel)
{
    (void) sel;
    load_seq = load_seq * 10 + 2;
    load_inits += base_inits + other_inits;
    load_wrong += self != (id) SubClass;
}
void extra_load (id self, SEL sel)
{
    (void) sel;
    load_seq = load_seq * 10 + 3;
    load_inits += base_inits + other_inits;
    load_wrong += self != (id) BaseClass;
}

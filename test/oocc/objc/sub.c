/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0's groundwork (oocc#118): main.c's test, its second module: the methods of a category of Base, Extra, which
** adds triple: and +version: and replaces Base's kind:, and (oocc#183) its +load. Its records are subclass.s's until
** the front end writes categories (step F); ASub's methods are asub.m's (oocc#186). */

#include "objctest.h"

int extra_kind (id self, SEL sel, int x) { (void) self; (void) sel; return 20 + x; }
int extra_triple (id self, SEL sel, int x) { (void) self; (void) sel; return 3 * x; }
int extra_version (id self, SEL sel, int x) { (void) self; (void) sel; return 7 + x; }

void extra_load (id self, SEL sel)
{
    (void) sel;
    load_seq = load_seq * 10 + 3;
    load_inits += base_inits + other_inits;
    load_wrong += self != (id) BaseClass;
}

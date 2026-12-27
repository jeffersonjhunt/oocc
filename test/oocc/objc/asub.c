/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0, step D (oocc#186): asub.m's twin for the host's build, ASub's, Counter's and Tally's methods as C
** functions by the names the front end gives them (spec/abi-65816.md section 14), whose records host.c writes; the
** instance variables by objctest.h's layouts. */

#include "objctest.h"

void _c_ASub_load (Class self, SEL _cmd)
{
    (void) _cmd;
    load_seq = load_seq * 10 + 2;
    load_inits += base_inits + other_inits;
    load_wrong += self != SubClass;
}
int _c_ASub_twice_C (Class self, SEL _cmd, int x)
{
    (void) _cmd;
    return 2 * super_count ((id) self, OBJC_SEL (count_C), x);
}
int _i_ASub_add_C (id self, SEL _cmd, int x) { (void) self; (void) _cmd; return x + 100; }
int _i_ASub_twice_C (id self, SEL _cmd, int x) { (void) _cmd; return 2 * super_add (self, OBJC_SEL (add_C), x); }
struct pt _i_ASub_point_C (id self, SEL _cmd, int k)
{
    struct pt p = super_point (self, _cmd, k);

    p.x += 1;
    return p;
}

int _i_Counter_add_C (id self, SEL _cmd, int x)
{
    struct counter_layout *c = (struct counter_layout *) self;

    (void) _cmd;
    c->count += x;
    c->tag = 'c';
    return c->count;
}
int _i_Counter_kind_C (id self, SEL _cmd, int count)
{
    (void) _cmd;
    return count + ((struct counter_layout *) self)->tag;
}
int _i_Tally_add_C (id self, SEL _cmd, int x)
{
    struct tally_layout *t = (struct tally_layout *) self;

    (void) _cmd;
    t->total += x;
    t->last = x;
    t->counter.count += 2 * x;
    return t->last;
}

/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0, step D (oocc#186): base.m's twin for the host's build, its methods as C functions by the names the front
** end gives them (spec/abi-65816.md section 14), whose records host.c writes; oocc#187: and Late's. */

#include <stdarg.h>
#include "objctest.h"

/* Base's */
void _c_Base_initialize (Class self, SEL _cmd)
{
    (void) _cmd;
    ++base_inits;
    base_last = (id) self;
}
int _c_Base_count_C (Class self, SEL _cmd, int x) { (void) self; (void) _cmd; return base_inits + x; }
void _c_Base_load (Class self, SEL _cmd)
{
    (void) _cmd;
    load_seq = load_seq * 10 + 1;
    load_inits += base_inits + other_inits;
    load_wrong += self != BaseClass;
}
int _i_Base_add_C (id self, SEL _cmd, int x) { (void) self; (void) _cmd; return x + 1; }
int _i_Base_kind_C (id self, SEL _cmd, int x) { (void) self; (void) _cmd; return 10 + x; }
int _i_Base_sum_C (id self, SEL _cmd, int n, ...)
{
    va_list ap;
    int s = 0;

    (void) self;
    (void) _cmd;
    va_start (ap, n);
    while (n-- > 0) {
        s += va_arg (ap, int);
    }
    va_end (ap);
    return s;
}
struct pt _i_Base_point_C (id self, SEL _cmd, int k)
{
    struct pt p;

    (void) self;
    (void) _cmd;
    p.x = k;
    p.y = 2 * k;
    p.z = 3 * k;
    return p;
}

/* Other's */
void _c_Other_initialize (Class self, SEL _cmd) { (void) self; (void) _cmd; ++other_inits; }
int _i_Other_add_C (id self, SEL _cmd, int x) { (void) self; (void) _cmd; return x + 1000; }
void _i_Other_doesNotRecognizeSelector_C (id self, SEL _cmd, SEL missing) { other_dnr (self, _cmd, missing); }
int _i_Other_kind_C (id self, SEL _cmd, int x) { (void) self; (void) _cmd; return 30 + x; }

/* Late's, a category of Other (oocc#187) */
void _c_Other_Late_load (Class self, SEL _cmd)
{
    (void) _cmd;
    load_seq = load_seq * 10 + 4;
    load_inits += base_inits + other_inits;
    load_wrong += self != OtherClass;
}

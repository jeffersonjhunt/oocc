/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0, step D (oocc#186): main.c's test, Base's and Other's methods, from which the front end writes their
** records (spec/abi-65816.md section 14), and (oocc#187) Late's, a category of Other, and the records of the protocols
** Base and Other adopt. base.c is its twin for the host's build. */

#include <stdarg.h>
#define OBJCTEST_IMPL
#include "objctest.h"
#import "classes.h"

@implementation Base
+ (void) initialize
{
    ++base_inits;
    base_last = self;
}
+ (int) count: (int) x { return base_inits + x; }
+ (void) load
{
    load_seq = load_seq * 10 + 1;
    load_inits += base_inits + other_inits;
    load_wrong += self != BaseClass;
}
- (int) add: (int) x { return x + 1; }
- (int) kind: (int) x { return 10 + x; }
- (int) sum: (int) n, ...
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
- (struct pt) point: (int) k
{
    struct pt p;

    p.x = k;
    p.y = 2 * k;
    p.z = 3 * k;
    return p;
}
@end

@implementation Other
+ (void) initialize { ++other_inits; }
- (int) add: (int) x { return x + 1000; }
- (void) doesNotRecognizeSelector: (SEL) missing { other_dnr (self, _cmd, missing); }   /* api.c's: it jumps back */
- (int) kind: (int) x { return 30 + x; }                        /* Root's, declared by it alone (oocc#187) */
@end

/* Late, a category of Other, which has no +load of its own */
@implementation Other (Late)
+ (void) load
{
    load_seq = load_seq * 10 + 4;
    load_inits += base_inits + other_inits;
    load_wrong += self != OtherClass;
}
@end

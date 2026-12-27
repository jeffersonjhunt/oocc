/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0, step D (oocc#186): main.c's test, its second module's classes: ASub's methods, and Plain, which has
** none, from which the front end writes their records, each a subclass of base.m's Base (spec/abi-65816.md section
** 14). The super sends are subclass.s's until the front end writes them (step E). asub.c is its twin for the host. */

#include "objctest.h"
#import "classes.h"

@implementation ASub
+ (void) load
{
    load_seq = load_seq * 10 + 2;
    load_inits += base_inits + other_inits;
    load_wrong += self != SubClass;
}
- (int) add: (int) x { return x + 100; }
- (int) twice: (int) x { return 2 * super_add (self, OBJC_SEL (add_C), x); }
- (struct pt) point: (int) k
{
    struct pt p = super_point (self, _cmd, k);

    p.x += 1;
    return p;
}
@end

@implementation Plain
@end

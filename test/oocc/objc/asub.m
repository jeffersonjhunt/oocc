/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0, step D (oocc#186): main.c's test, its second module's classes: ASub's methods, Plain, which has none,
** and Counter's and Tally's, with instance variables, from which the front end writes their records, each a subclass
** of base.m's Base (spec/abi-65816.md section 14). The super sends are message expressions (oocc#117), one of them
** by the _stk entry (a struct result). asub.c is its twin for the host. */

#define OBJCTEST_IMPL
#include "objctest.h"
#import "classes.h"

@implementation ASub
+ (void) load
{
    load_seq = load_seq * 10 + 2;
    load_inits += base_inits + other_inits;
    load_wrong += self != SubClass;
}
+ (int) twice: (int) x { return 2 * [super count: x]; }        /* super from a class method: Base's metaclass */
- (int) add: (int) x { return x + 100; }
- (int) twice: (int) x { return 2 * [super add: x]; }
- (struct pt) point: (int) k
{
    struct pt p = [super point: k];

    p.x += 1;
    return p;
}
@end

@implementation Plain
@end

/* Instance variables by their bare names (R242-2): the struct Counter lays out after Base's isa, Tally's after
** Counter's, as objctest.h's counter_layout and tally_layout, which main.c reads them by */
@implementation Counter
- (int) add: (int) x
{
    count += x;
    tag = 'c';
    return count;
}
- (int) kind: (int) count { return count + tag; }                       /* a parameter hides the variable */
@end

@implementation Tally
- (int) add: (int) x
{
    total += x;
    last = x;
    count += 2 * x;                                                     /* Counter's, from Tally */
    return last;
}
@end

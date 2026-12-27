/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* bench: the Objective-C message send as the front end compiles it (oocc#117), msgsend.c's twin: the same two
** classes, Base and Sub, their records the front end's from the @implementation below, and the same loops of LOOPS
** calls, each a function of its own so that the profile gives its cycles, each a message expression where msgsend.c
** calls _objc_msgSend by a prototype:
**
**   empty    no call: the loop's own cost
**   direct   a C call of the method's function
**   send     a send, cached: [obj add: i]
**   class    a class method, cached: [Base count: i]
**   nil      a send to nil
**
** It prints a checksum of every result. A measurement, not a test, and not in bench.py's set: the figures go on issue
** 117 beside msgsend.c's. Built with -O and run in run816 with a profile, each loop's cycles less the empty loop's,
** over LOOPS, are a send's.
*/

#import <objc/objc.h>
#include <stdio.h>

#define LOOPS   1000

@interface Base
+ (int) count: (int) x;
- (int) add: (int) x;
- (int) kind: (int) x;
@end

@interface Sub : Base
- (int) up: (int) x;
@end

@implementation Base
+ (int) count: (int) x { return x + 3; }
- (int) add: (int) x { return x + 1; }
- (int) kind: (int) x { return x + 2; }
@end

@implementation Sub
- (int) kind: (int) x { return x + 4; }
- (int) up: (int) x { return [super add: x]; }
@end

static unsigned short loop_empty (id obj, SEL sel)
/* As msgsend.c's: i + sel, the loop's own cost */
{
    unsigned short s = 0;
    int i;

    for (i = 0; i < LOOPS; ++i) {
        (void) obj;
        s += (unsigned short) (i + sel);
    }
    return s;
}

static unsigned short loop_direct (id obj)
{
    unsigned short s = 0;
    int i;

    for (i = 0; i < LOOPS; ++i) {
        s += (unsigned short) _i_Base_add_C (obj, @selector (add:), i);
    }
    return s;
}

static unsigned short loop_send (id obj)
{
    unsigned short s = 0;
    int i;

    for (i = 0; i < LOOPS; ++i) {
        s += (unsigned short) [obj add: i];
    }
    return s;
}

static unsigned short loop_class (void)
{
    unsigned short s = 0;
    int i;

    for (i = 0; i < LOOPS; ++i) {
        s += (unsigned short) [Base count: i];
    }
    return s;
}

static unsigned short loop_nil (void)
{
    unsigned short s = 0;
    int i;

    for (i = 0; i < LOOPS; ++i) {
        s += (unsigned short) [nil add: i];
    }
    return s;
}

int main (void)
{
    unsigned long sum = 0;
    id b = class_createInstance (objc_getClass ("Base"), 0);
    id s = class_createInstance (objc_getClass ("Sub"), 0);

    /* Fill the cache: the loops below each time the same send */
    sum += (unsigned) [b add: 1];
    sum += (unsigned) [Base count: 1];
    sum += (unsigned) [s up: 1];

    sum = sum * 31 + loop_empty (b, @selector (add:));
    sum = sum * 31 + loop_direct (b);
    sum = sum * 31 + loop_send (b);
    sum = sum * 31 + loop_class ();
    sum = sum * 31 + loop_nil ();
    sum += (unsigned) [s kind: 1];
    printf ("%lu\n", sum & 0xFFFFFFFFUL);
    return 0;
}

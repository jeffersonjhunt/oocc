/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#249: main.c's test of instancetype, NSObject's +alloc, +new and -init now its, on ns.h's classes (nsobject.m
** implements them): [[Car alloc] init] is a Car, both -inits run, Vehicle's then Car's; Racer's +new, a subclass's
** class method, gives a Racer with both; a result kept as its superclass and as an id is still the class made; and
** sends chained on a result ([[[Car alloc] init] me], then [[t me] made], typed now by the classes' @interfaces, before
** through id) give what they did; every object freed, the heap back where it was. The code generated is what it was
** with id: instancetype changes only the types the compiler checks. instancetype.c is its twin for the host's build. */

#include "objctest.h"
#import "ns.h"

void itype (void)
{
    long h = heap_free ();
    Car *c = [[Car alloc] init];
    Racer *r = [Racer new];
    Vehicle *v = [[Car alloc] init];
    id o = [[Racer alloc] init];
    Car *t = [[[Car alloc] init] me];

    check (159, [c doors] * 10 + [c made], 41);
    check (160, ([r class] == [Racer class]) * 100 + [r doors] * 10 + [r made], 141);
    check (161, [v isMemberOfClass: [Car class]] * 10 + [o isMemberOfClass: [Racer class]], 11);
    check (162, [t doors] * 10 + [[t me] made], 41);
    [c release];
    [r release];
    [v release];
    [o release];
    [t release];
    check (163, heap_free () == h, 1);
}

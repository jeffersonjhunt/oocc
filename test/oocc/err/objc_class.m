/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#186: a class's declarations refused, one error on each line marked ERR, and the rest compiled with no other
** message: a class declared twice and implemented twice, a superclass with no @interface (only named by @class, or
** not at all), and a method defined in an @implementation with no declaration in its class's @interface or a
** superclass's (an override, declared by its superclass alone, is no error). R242-3: a method defined with types its
** declaration doesn't give; R242-4: a C declaration in a class's body, one error and the methods after it parsed;
** R242-7: an @interface in a function; oocc#188: instance variables in a class's @implementation, braces inside
** them, skipped as a whole, the method after them parsed. And one warning on each line marked WARN: a declared method never defined
** (R242-3), and a class pointer's const dropped (R242-5). */

#include <objc/objc.h>

@class Later;

@interface Shape
- (int) sides;
- (long) scale: (long) x;
- (int) edges;                                          /* WARN */
@end

@interface Shape                                        /* ERR */
- (int) corners;
@end

@interface Square : Later                               /* ERR */
@end

@interface Circle : Nowhere                             /* ERR */
@end

@interface Kite : Shape
@end

@implementation Shape
- (int) sides { return 4; }
- (int) area: (int) scale { return scale; }             /* ERR */
- (int) scale: (int) x { return x; }                    /* ERR */
@end

@implementation Shape                                   /* ERR */
@end

@implementation Kite
static int helper (int v) { return v + 1; }             /* ERR */
- (int) sides { return 4; }
@end

@interface Rhombus : Shape
@end

@implementation Rhombus
{                                                       /* ERR */
    struct { int a; } inner;
    int after;
}
- (int) sides { return 4; }
@end

Shape *unconst (const Shape *p)
{
    Shape *q = p;                                       /* WARN */
    return q;
}

int between (void)
{
    @interface Inner                                    /* ERR */
    @end
    return 1;
}

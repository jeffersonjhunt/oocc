/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#186: a class's declarations refused, one error on each line marked ERR, and the rest compiled with no other
** message: a class declared twice and implemented twice, a superclass with no @interface (only named by @class, or
** not at all), and a method defined in an @implementation with no declaration in its class's @interface. */

#include <objc/objc.h>

@class Later;

@interface Shape
- (int) sides;
@end

@interface Shape                                        /* ERR */
- (int) corners;
@end

@interface Square : Later                               /* ERR */
@end

@interface Circle : Nowhere                             /* ERR */
@end

@implementation Shape
- (int) sides { return 4; }
- (int) area: (int) scale { return scale; }             /* ERR */
@end

@implementation Shape                                   /* ERR */
@end

int between (void)
{
    return 1;
}

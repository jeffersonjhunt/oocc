/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#249: NSObject's +alloc, +new and -init are instancetype, so a send's result has the receiver's class, and a
** send through it is checked by that class's @interface: one warning on each line marked WARN, a method Foo
** doesn't have (Other's), through [[Foo alloc] init], [Foo new], a subclass's and super's; none for a method it
** has, or through an id or a Class, whose result stays id (typed by the selector's first declaration). Before
** instancetype each gave none: the result was id. R253-1: ?: of two unrelated classes' results (Foo and Other) is
** id, with a warning, as clang's "incompatible operand types"; err/instancetype-compiles.m has the ?: that give
** none. */

#import <Foundation/Foundation.h>

@interface Foo : NSObject
- (int) known;
@end

@interface Other : NSObject
- (int) unknown;
- (int) missing;
@end

@interface Bar : Foo
- (int) more;
@end

@implementation Bar
- (int) more
{
    int r = [[super init] known];

    [[super init] unknown];                             /* WARN */
    return r;
}
@end

int f (int x, id any, Class cls)
{
    int r = [[[Foo alloc] init] known];

    [[[Foo alloc] init] unknown];                       /* WARN */
    [[Foo new] unknown];                                /* WARN */
    r += [[Bar new] more];
    [[[Bar alloc] init] missing];                       /* WARN */
    r += [[any init] unknown];
    r += [[cls new] unknown];
    r += (x ? [Foo new] : [Other new]) == any;          /* WARN */
    return r;
}

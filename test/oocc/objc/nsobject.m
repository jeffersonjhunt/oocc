/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#188: main.c's test, NSObject's methods (libsrc/objc/NSObject.m), each checked once on ns.h's classes, which
** this module implements but for Tracked (refcount.m): +new and -init, each class's -init run, its superclass's first;
** -class and +class, the class itself, not its metaclass; -superclass and +superclass; -isKindOfClass: up the whole
** chain, and not down it; -isMemberOfClass:; -respondsToSelector: for a method of the class's own, a superclass's, a
** category's, and none; -conformsToProtocol: for a protocol a superclass adopts (which class_conformsToProtocol
** doesn't find), and +conformsToProtocol:; -performSelector: and -performSelector:withObject:, the argument where
** the method reads it; -isEqual: (-hash unchecked: with identity equality it has nothing more to show); and a class
** answering NSObject's instance methods, a root's metaclass's superclass being the root (oocc#188). nsobject.c is
** its twin for the host's build. */

#include <stdlib.h>
#include "objctest.h"
#import "ns.h"
#import "classes.h"

/* oocc#267, objc/literal_modules (strings.m): this module's one literal, so its __OBJC_STR_0, as strings.m has its own */
NSString *other_literal (void)
{
    return @"other";
}

@implementation Vehicle
- (id) init
{
    self = [super init];
    made = 1;
    return self;
}
- (int) made { return made; }
- (id) me { return self; }
- (id) echo: (id) o { return o; }
@end

@implementation Vehicle (Wheels)
- (int) wheels { return 4; }
@end

@implementation Car
- (id) init
{
    self = [super init];
    doors = 4;
    return self;
}
- (int) doors { return doors; }
@end

@implementation Racer
@end

long heap_free (void)
{
    return (long) _heapmemavail ();
}

void nsobject (void)
{
    Racer *r = [Racer new];
    Car *c = [[Car alloc] init];

    check (123, [r class] == [Racer class] && [Racer class] == objc_getClass ("Racer"), 1);
    check (124, [r doors] * 10 + [r made], 41);                                 /* both -inits, by +new */
    check (125, [r superclass] == [Car class] && [Racer superclass] == [Car class] &&
                [NSObject superclass] == Nil, 1);
    check (126, [r isKindOfClass: [Vehicle class]] * 1000 + [r isKindOfClass: [NSObject class]] * 100 +
                [c isKindOfClass: [Racer class]] * 10 + [r isKindOfClass: [Racer class]], 1101);
    check (127, [r isMemberOfClass: [Racer class]] * 10 + [r isMemberOfClass: [Car class]], 10);
    check (128, [r respondsToSelector: @selector (doors)] * 1000 + [r respondsToSelector: @selector (made)] * 100 +
                [r respondsToSelector: @selector (wheels)] * 10 + [r respondsToSelector: @selector (twice:)], 1110);
    check (129, [r conformsToProtocol: @protocol (Movable)] * 100 + [r conformsToProtocol: @protocol (Root)] * 10 +
                [Racer conformsToProtocol: @protocol (Movable)], 101);
    check (130, [r performSelector: @selector (me)] == r &&
                [r performSelector: @selector (echo:) withObject: c] == c, 1);
    check (131, [r isEqual: r] * 10 + [r isEqual: c], 10);
    check (132, [Racer respondsToSelector: @selector (new)] * 100 + [Racer respondsToSelector: @selector (doors)] * 10 +
                [Racer isKindOfClass: [NSObject class]], 101);
    [r release];
    [c release];
}

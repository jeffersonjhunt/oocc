/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#249 (R253-2): what instancetype's results must still do, compiled with no message at all, warning or error:
** a subclass's result kept as its superclass, and as an id; and (R253-1) ?: by Objective-C's rule, an object pointer
** against nil (an id) giving id, a class against its subclass or superclass giving the superclass, two of one class
** giving that class, and a send to its result typed by that class. R253-3: an older file's `typedef id
** instancetype;`, the compiler's own typedef's type, is taken silently. Two unrelated classes give id with a warning:
** err/instancetype-send.m has it. */

#import <Foundation/Foundation.h>

typedef id instancetype;

@interface Foo : NSObject
- (int) known;
@end

@interface Sub : Foo
@end

int f (int x, Foo *p, Foo *q)
{
    Foo *a = [Sub new];
    Foo *b = [[Sub alloc] init];
    NSObject *c = [Foo new];
    id o = [[Foo alloc] init];
    Foo *d = x ? [Foo new] : nil;
    Foo *e = x ? [Foo new] : [Sub new];
    Foo *g = x ? [Sub new] : [Foo new];
    NSObject *n = x ? [Foo new] : [NSObject new];
    Foo *h = x ? p : q;
    int r = [(x ? [Foo new] : [Sub new]) known];

    return r + [a known] + [b known] + (c == o) + [d known] + [e known] + [g known] + (n == o) + [h known];
}

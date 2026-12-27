/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#185: until each is built, every Objective-C '@' construct is refused, one error on the line marked ERR, and
** skipped whole (to its @end, its ';', or the end of its parentheses and braces), so that nothing in it is taken as C
** and the C between them gives no other message. A construct accepted silently would compile to nothing. R239-2: an
** Objective-C string split in two, @"a" @"b", and a signed number, @-1, are one literal each. */

@class Foo, Bar;                                        /* ERR */

@interface Foo : Bar                                    /* ERR */
{
    int x;
}
- (int) m: (int) a;
@property int y;
@end

@protocol P;                                            /* ERR */

@protocol Q <P>                                         /* ERR */
- (void) q;
@optional
- (void) r;
@end

@implementation Foo                                     /* ERR */
- (int) m: (int) a { return a + x; }
@end

@compatibility_alias Baz Foo;                           /* ERR */

int between = 1;

@end                                                    /* ERR */

@bogus                                                  /* ERR */

int f (int y)
{
    int z = 0;
    @try {                                              /* ERR */
        z = 1;
    } @catch (id e) {
        z = 2;
    } @finally {
        z = 3;
    }
    @throw z;                                           /* ERR */
    @synchronized (z) {                                 /* ERR */
        z = 4;
    }
    @autoreleasepool {                                  /* ERR */
        z = 5;
    }
    z = (int) @selector (m:);                           /* ERR */
    z = (int) @encode (struct { int a; });              /* ERR */
    z = (int) @protocol (P);                            /* ERR */
    z = (int) @"a string";                              /* ERR */
    z = (int) @[ 1, 2 ];                                /* ERR */
    z = (int) @"split" @" string";                      /* ERR */
    z = (int) @-1;                                      /* ERR */
    return y + z + between;
}

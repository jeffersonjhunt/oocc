/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#187: the diagnostics of protocols and categories, each on its line: a warning (WARN) for a send to id<P> of
** a selector neither P nor a protocol it adopts declares, for a send to Foo<P> * that neither Foo nor P has, and for a
** required method of an adopted protocol that the @implementation doesn't define (said on its @implementation's
** line); an error (ERR) for @protocol (X) of a protocol not declared, adopting one not declared, a protocol defined
** twice, a category of a class with no @interface, a category's @implementation with no @interface of the category,
** a category implemented twice, and a category's method that no @interface declares. R246: no warning for a required
** method a category of the class declares (it implements it, perhaps in another module); an error for declarations
** of a selector that disagree, a class's and its protocol's; for protocols on a class's name with no pointer on it; for
** a protocol adopted whose definition isn't seen, said on the @implementation's line; for a protocol adopting itself;
** for instance variables in a category or a protocol; and for protocols on a type that is neither id nor a class's.
** Nothing else is said: each refused construct is skipped whole. */

#import <objc/objc.h>

@protocol Q
- (int) q: (int) x;
@end

@protocol P <Q>
- (int) p: (int) x;
@optional
- (int) maybe: (int) x;
@end

@protocol P                                             /* ERR */
- (int) again: (int) x;
@end

@interface Foo <P>
- (int) foo: (int) x;
@end

@interface Other                                        /* frob:'s declaration, which types a send */
- (int) frob: (int) x;
@end

@interface Bad <Nope>                                   /* ERR */
@end

@interface Foo (Cat)
- (int) cat: (int) x;
@end

@interface Ghost (Cat)                                  /* ERR */
- (int) boo: (int) x;
@end

@implementation Foo                                     /* WARN */
- (int) foo: (int) x { return x; }
- (int) p: (int) x { return x + 1; }
@end

@implementation Foo (Cat)
- (int) cat: (int) x { return x + 2; }
- (int) stray: (int) x { return x + 3; }                /* ERR */
@end

@implementation Foo (Cat)                               /* ERR */
- (int) cat: (int) x { return x; }
@end

@implementation Foo (Missing)                           /* ERR */
- (int) gone: (int) x { return x; }
@end

int f (id<P> o, Foo<Q> *foo)
{
    int r = 0;

    r += [o p: 1];
    r += [o q: 2];                                      /* through the protocol P adopts */
    r += [o maybe: 3];                                  /* an optional one */
    r += [o foo: 4];                                    /* WARN */
    r += [foo cat: 5];                                  /* Foo's category */
    r += [foo q: 6];
    r += [foo frob: 7];                                 /* WARN */
    (void) @protocol (Q);
    (void) @protocol (X);                               /* ERR */
    return r;
}

@protocol Later
- (int) later;
@end

@interface Bar <Later>
@end

@interface Bar (Impl)
- (int) later;
@end

@implementation Bar                                     /* no warning: Bar (Impl) declares later */
@end

@protocol Wide
- (long) wide: (long) x;
@end

@interface Narrow <Wide>
- (int) wide: (int) x;                                  /* ERR */
@end

typedef Foo<Q> FooQ;                                    /* ERR */

@protocol Fwd;

@protocol Uses <Fwd>
@end

@interface User <Uses>
@end

@implementation User                                    /* ERR */
@end

@protocol Loop <Loop>                                   /* ERR */
@end

@interface Foo (Vars) { int v; }                        /* ERR */
@end

@protocol Bare { int v; }                               /* ERR */
@end

extern SEL<Q> sq;                                       /* ERR */

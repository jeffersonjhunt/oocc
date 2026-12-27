/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#249: instancetype is only a method's result type, written alone: anywhere else a type is named it is refused,
** one error on each line marked ERR (a variable at file scope and in a function, a function's result and parameter,
** a cast, sizeof, a struct's member, a typedef, a method's parameter, and a method's result with more than the name),
** and taken as id, so nothing after it gives another message. As a method's result it gives none. */

#import <Foundation/Foundation.h>

instancetype global;                                    /* ERR */

instancetype maker (void);                              /* ERR */

void taker (instancetype o);                            /* ERR */

struct holder {
    instancetype member;                                /* ERR */
};

typedef instancetype Self;                              /* ERR */

@interface Foo : NSObject
- (instancetype) initWith: (instancetype) other;        /* ERR */
- (instancetype *) many;                                /* ERR */
- (instancetype) copied;
+ (instancetype) made;
@end

int f (id o)
{
    instancetype local = o;                             /* ERR */
    int n = (int) sizeof (instancetype);                /* ERR */

    return n + (int) (long) (instancetype) local;       /* ERR */
}

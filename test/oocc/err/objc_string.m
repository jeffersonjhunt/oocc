/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#189: an Objective-C string literal, @"...", is an NSString's: in a file that hasn't seen NSString's @interface
** (<Foundation/NSString.h>) each is refused, one error on the line marked ERR, @"a" @"b" one literal, in code and in
** an initializer alike; and a wide one, @L"...", is refused wherever it is. Never the constant 0, silently. */

#include <objc/objc.h>

id f (void)
{
    id a = @"plain";                                    /* ERR */
    id b = @"split" @" in two";                         /* ERR */
    id c = @L"wide";                                    /* ERR */
    return a == b? c : a;
}

static id s = @"static";                                /* ERR */

id g (void)
{
    return s;
}

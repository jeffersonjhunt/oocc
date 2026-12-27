/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#117: a message expression's diagnostics, each on its line: a warning (WARN) for a selector no method
** declares, sent as a call without a prototype; for two declarations of a selector that disagree, sent to an id;
** and for a method a class-typed receiver's @interface doesn't have; an error (ERR) for super outside a method, a
** message with no ']', and one with a keyword and no argument; and in an initializer (R243-2) a send after a comma
** where the braces are elided, not written in parentheses, and (R243-7) a '[' and a variable taken for a designator,
** each said once. Nothing else is said: no error runs on past its line. */

#import <objc/objc.h>

@interface One
- (int) take: (int) x;
- (int) same: (int) x;
@end

@interface Two
- (long) take: (long) x;
- (int) same: (int) x;
@end

int f (id o, One *one)
{
    int r = 0;

    [o nothing: 1];                                     /* WARN */
    r += [o take: 2];                                   /* WARN */
    r += [o same: 3];
    [one missing];                                      /* WARN */
    r += [super same: 4];                               /* ERR */
    r += [o same: 5;                                    /* ERR */
    r += [o same: ];                                    /* ERR */
    r += [one same: 6];
    {
        int a[2][2] = { 1, [o same: 7], 3 };                /* ERR */
        int d[3] = { [r] = 4 };                             /* ERR */
        r += a[0][1] + d[0];
    }
    return r;
}

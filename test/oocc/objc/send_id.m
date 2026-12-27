/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#117, objc/send_id: a send to an id is typed by the first declaration of its selector in the file. Each
** argument is converted to the type that declaration gives it, and its result read as it says: a long argument made
** from an int (two bytes more in its slot, the method reading all four), a long result (its high word in X), a
** struct result (by the _stk entry), and a char argument made from an int, beside an int after it. Each must give
** the method's value. The exit code is the first check that failed; all pass: 0. */

#import <objc/objc.h>

struct six {
    int a, b, c;
};

@interface Wide
- (long) widen: (long) v;
- (struct six) six: (int) k;
- (int) low: (char) c then: (int) d;
@end

@implementation Wide
- (long) widen: (long) v { return v * 3; }
- (struct six) six: (int) k
{
    struct six s;

    s.a = k;
    s.b = k + 1;
    s.c = k + 2;
    return s;
}
- (int) low: (char) c then: (int) d { return c * 1000 + d; }
@end

int main (void)
{
    id o = class_createInstance (objc_getClass ("Wide"), 0);
    int i = -30000;
    int big = 0x0141;
    struct six s;

    if ([o widen: i] != -90000L) {                                     /* an int made a long, sign and all */
        return 1;
    }
    if ([o widen: 70000L] != 210000L) {                                /* a long result's high word */
        return 2;
    }
    s = [o six: 7];
    if (s.a * 100 + s.b * 10 + s.c != 789) {
        return 3;
    }
    if ([o low: big then: 5] != 'A' * 1000 + 5) {                      /* an int made a char */
        return 4;
    }
    return 0;
}

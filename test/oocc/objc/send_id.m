/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#117, objc/send_id: a send to an id is typed by the first declaration of its selector in the file. Each
** argument is converted to the type that declaration gives it, and its result read as it says: a long argument made
** from an int (two bytes more in its slot, the method reading all four), a long result (its high word in X), a
** struct result (by the _stk entry), a char argument in its 2-byte slot with the int after it in its own, and
** (R243-3) a 4-byte struct argument in its slot, as a prototyped C call passes it. Each must give the method's value.
** And (R243-6) a nil send of a long long result and of a struct result, both by a hidden address, gives 0 (the
** struct's temporary first filled by a send that isn't nil). The exit code is the first check that failed; all pass:
** 0. */

#import <objc/objc.h>

struct six {
    int a, b, c;
};

struct p4 {
    int x, y;
};

@interface Wide
- (long) widen: (long) v;
- (struct six) six: (int) k;
- (int) low: (char) c then: (int) d;
- (int) at: (struct p4) p;
- (long long) ll: (int) x;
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
- (int) low: (char) c then: (int) d { return c * 100 + d; }
- (int) at: (struct p4) p { return p.x * 100 + p.y; }
- (long long) ll: (int) x { return (long long) x * 1000000000LL; }
@end

int main (void)
{
    id o = class_createInstance (objc_getClass ("Wide"), 0);
    int i = -30000;
    int big = 0x0141;
    struct six s;
    struct p4 p;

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
    if ([o low: big then: 5] != 'A' * 100 + 5) {                       /* a char's slot, the int after it */
        return 4;
    }
    p.x = 12;
    p.y = 34;
    if ([o at: p] != 1234) {                                           /* a 4-byte struct in its slot */
        return 5;
    }
    if ([o ll: 3] != 3000000000LL || [nil ll: 5] != 0) {               /* nil: a hidden result zeroed */
        return 6;
    }
    s = [o six: 7];
    s = [nil six: 7];
    if (s.a != 0 || s.b != 0 || s.c != 0) {                           /* and a struct's */
        return 7;
    }
    return 0;
}

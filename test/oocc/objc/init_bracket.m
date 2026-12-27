/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#117, objc/init_bracket: in an Objective-C file's initializer a '[' begins a message or a designator, by the
** token after it (the owner's rule on issue 117): { [obj count], 2 } takes the send's value, { [1] = 5 } stays a
** designator, and so does { [K] = 6 }, an enum constant; a nested { [obj count] } is a send, and so is a class's
** { [Tally count] }; and (R243-1) in a braced struct, a send after a comma, { 1, [obj count] }. The exit code is the
** first check that failed; all pass: 0. */

#import <objc/objc.h>

@interface Tally
+ (int) count;
- (int) count;
@end

@implementation Tally
+ (int) count { return 40; }
- (int) count { return 9; }
@end

enum { K = 2 };

struct inner {
    int p[2];
    int q;
};

struct two {
    int a, b;
};

int main (void)
{
    id obj = class_createInstance (objc_getClass ("Tally"), 0);
    int a[3] = { [obj count], 2 };
    int b[3] = { [1] = 5 };
    int c[3] = { [K] = 6 };
    struct inner s = { { [obj count] }, 3 };
    int d[2] = { [Tally count] };
    struct two t = { 1, [obj count] };

    if (a[0] != 9 || a[1] != 2 || a[2] != 0) {
        return 1;
    }
    if (b[0] != 0 || b[1] != 5 || b[2] != 0) {
        return 2;
    }
    if (c[0] != 0 || c[1] != 0 || c[2] != 6) {
        return 3;
    }
    if (s.p[0] != 9 || s.p[1] != 0 || s.q != 3) {
        return 4;
    }
    if (d[0] != 40 || d[1] != 0) {
        return 5;
    }
    if (t.a != 1 || t.b != 9) {
        return 6;
    }
    return 0;
}

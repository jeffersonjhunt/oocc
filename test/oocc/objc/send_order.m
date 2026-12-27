/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#117, objc/send_order: a send evaluates its receiver first, then its arguments left to right, each once
** (spec/abi-65816.md section 14). Each records itself in a log as it is evaluated: the receiver 'r', the arguments
** their digits. By __objc_msgSend, and by the _stk entry (a struct result); to nil, whose arguments are still
** evaluated though nothing is called; and with a send as an argument, evaluated in its turn. The exit code is the
** first check that failed; all pass: 0. */

#import <objc/objc.h>
#include <string.h>

struct trio {
    int a, b, c;
};

@interface Order
- (int) a: (int) x b: (int) y c: (int) z;
- (struct trio) trio: (int) x b: (int) y c: (int) z;
@end

@implementation Order
- (int) a: (int) x b: (int) y c: (int) z { return x * 100 + y * 10 + z; }
- (struct trio) trio: (int) x b: (int) y c: (int) z
{
    struct trio t;

    t.a = x;
    t.b = y;
    t.c = z;
    return t;
}
@end

static char seen[32];
static unsigned n;
static id obj;

static id recv (id r)
/* The receiver r, logged */
{
    seen[n++] = 'r';
    return r;
}

static int arg (int v)
/* The argument v (a digit), logged */
{
    seen[n++] = (char) ('0' + v);
    return v;
}

static int logged (const char *want)
/* 1 if the log is want; the log emptied */
{
    int same;

    seen[n] = '\0';
    same = strcmp (seen, want) == 0;
    n = 0;
    return same;
}

int main (void)
{
    struct trio t;

    obj = class_createInstance (objc_getClass ("Order"), 0);
    if ([recv (obj) a: arg (1) b: arg (2) c: arg (3)] != 123 || !logged ("r123")) {
        return 1;
    }
    t = [recv (obj) trio: arg (4) b: arg (5) c: arg (6)];              /* by _stk */
    if (t.a * 100 + t.b * 10 + t.c != 456 || !logged ("r456")) {
        return 2;
    }
    if ([recv (nil) a: arg (7) b: arg (8) c: arg (9)] != 0 || !logged ("r789")) {
        return 3;
    }
    if ([recv (obj) a: arg (1) b: [recv (obj) a: arg (2) b: arg (3) c: arg (4)] c: arg (5)] != 100 + 2340 + 5 ||
        !logged ("r1r2345")) {
        return 4;
    }
    return 0;
}

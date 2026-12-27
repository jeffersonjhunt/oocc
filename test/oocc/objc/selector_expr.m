/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#117, objc/selector_expr: @selector (m) is the selector ld65 numbers for m, by the front end's mangling of its
** name (spec/abi-65816.md section 14: '_' written "__", ':' written "_C"), for a one-keyword name, a two-keyword one
** and one with '_' in it. Each must be the selector the class's method list holds for it, and sel_registerName's
** number for the same name, and sel_getName must give back its name. The exit code is the first check that failed;
** all pass: 0. */

#import <objc/objc.h>

@interface Sels
- (int) add: (int) x;
- (int) initWithX: (int) x y: (int) y;
- (int) do_it: (int) x;
@end

@implementation Sels
- (int) add: (int) x { return x + 1; }
- (int) initWithX: (int) x y: (int) y { return x + y; }
- (int) do_it: (int) x { return x - 1; }
@end

static int named (const char __far *a, const char *b)
/* 1 if the far string a is b (0 is no string) */
{
    if (a == 0) {
        return 0;
    }
    for (; *a == *b; ++a, ++b) {
        if (*a == '\0') {
            return 1;
        }
    }
    return 0;
}

static int same (Class cls, SEL s, const char *name)
/* 1 if s is the selector name: its method's in cls's list, sel_registerName's, and named so */
{
    Method m = class_getInstanceMethod (cls, s);

    return m != 0 && m->sel == s && sel_registerName (name) == s && named (sel_getName (s), name);
}

int main (void)
{
    Class cls = objc_getClass ("Sels");

    if (!same (cls, @selector (add:), "add:")) {
        return 1;
    }
    if (!same (cls, @selector (initWithX:y:), "initWithX:y:")) {
        return 2;
    }
    if (!same (cls, @selector (do_it:), "do_it:")) {
        return 3;
    }
    if (@selector (add:) == @selector (do_it:)) {
        return 4;
    }
    return 0;
}

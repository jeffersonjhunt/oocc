/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#189: main.c's checks of NSString, NSMutableString and @"..." (<Foundation/NSString.h>, libsrc/objc/NSString.m,
** the literals' records the front end's). strings.c is its twin for the host's build, each value worked out by the C
** library (strlen, strcmp, memcmp) from the same bytes, so the two agree only if the methods do what C does.
**   objc/strings: each method at its edges (index 0 and the length, the empty string, a prefix or suffix longer than
**     the string), compare: by unsigned bytes (a byte past $7F after 'a'), then the length;
**   objc/string_equal_hash: a literal, a heap copy and a mutable string built by appends, the same bytes, are
**     isEqual: and have one hash (step I's dictionary finds a key by them); a string isn't equal to another object,
**     nor to one of another root class, Base, which has no isKindOfClass: (R266-5);
**   objc/mutable_append: appendString: across many growths, and of the string to itself (its buffer moved while
**     read), the '\0' kept after the bytes;
**   objc/string_heap: the heap back where it was once a pool holding strings of every kind drains; a literal
**     retained and released more times than that, unchanged;
**   objc/literal_record: a literal's record read by the layout spec/abi-65816.md section 14 gives, in this model;
**   objc/literal_shared: equal literals in a file one record, others not (a '\0' inside one among its bytes, and
**     the byte after it read, R266-3), @"a" @"b" and @"a" "b" one literal, C's escapes, a literal in a static and a
**     file-scope initializer;
**   objc/literal_modules: nsobject.m's literal, the first of its module as strings.m's @"init" is of this one (each
**     __OBJC_STR_0, R266-2), its own bytes and equal to this module's;
**   objc/description: an object's and a class's -description, its class's name; a string's, itself. */

#include <string.h>
#include <limits.h>
#include "objctest.h"
#import "ns.h"

static NSString *file_scope = @"init";

/* A literal's record, by section 14: NSString's instance */
struct cstr_layout {
    Class isa;
    unsigned owners;
    unsigned length;
    const char *bytes;
};

static NSString *same_elsewhere (void)
{
    return @"same";
}

void strings (void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    NSString *hw = [NSString stringWithUTF8String: "hello, world"];
    NSString *hi = @"\x80\xff";
    NSMutableString *m;
    NSString *k1, *k2;
    NSMutableString *k3;
    id o, b;
    long h;
    static NSString *in_static = @"init";
    int i;

    /* objc/strings */
    check (168, [@"abc" length], 3);
    check (169, [@"" length], 0);
    check (170, [hw length], 12);
    check (171, [hw characterAtIndex: 0] * 256 + [hw characterAtIndex: 11], 'h' * 256 + 'd');
    check (172, [hi characterAtIndex: 1], 255);
    check (173, [@"abc" compare: @"abd"], -1);
    check (174, [@"abd" compare: @"abc"], 1);
    check (175, [@"abc" compare: [NSString stringWithUTF8String: "abc"]], 0);
    check (176, [@"ab" compare: @"abc"] * 10 + [@"abc" compare: @"ab"], -9);
    check (177, [@"\x80" compare: @"a"], 1);
    check (178, [@"" compare: @"a"] * 10 + [@"" compare: @""], -10);
    check (179, [hw hasPrefix: @"hello"] * 1000 + [hw hasPrefix: @""] * 100 + [hw hasPrefix: @"hello, world!!"] * 10 +
                [hw hasPrefix: @"world"], 1100);
    check (180, [hw hasSuffix: @"world"] * 1000 + [hw hasSuffix: @""] * 100 + [hw hasSuffix: @"0hello, world"] * 10 +
                [hw hasSuffix: @"hello"], 1100);
    check (181, [@"hello, world" isEqualToString: hw] * 1000 + [@"hello, worle" isEqualToString: hw] * 100 +
                [hw isEqualToString: nil] * 10 + [@"" isEqualToString: [NSString stringWithUTF8String: ""]], 1001);
    check (182, strcmp ([[hw substringFromIndex: 7] UTF8String], "world") == 0 &&
                [[hw substringFromIndex: 7] length] == 5, 1);
    check (183, [[hw substringFromIndex: 12] length] * 10 + [[hw substringFromIndex: 0] isEqualToString: hw], 1);
    check (184, strcmp ([[hw substringToIndex: 5] UTF8String], "hello") == 0 &&
                [[hw substringToIndex: 0] length] == 0 && [[hw substringToIndex: 12] isEqualToString: hw], 1);
    check (185, strcmp ([@"abc" UTF8String], "abc") == 0 && strcmp ([@"" UTF8String], "") == 0 &&
                strcmp ([[[NSString new] autorelease] UTF8String], "") == 0, 1);
    check (186, [[NSMutableString stringWithUTF8String: "x"] isKindOfClass: [NSMutableString class]] * 10 +
                [hw isKindOfClass: [NSMutableString class]], 10);

    /* objc/string_equal_hash */
    k1 = @"key";
    k2 = [NSString stringWithUTF8String: "key"];
    k3 = [[[NSMutableString alloc] init] autorelease];
    [k3 appendString: @"k"];
    [k3 appendString: @"ey"];
    check (187, [k1 hash] == [k2 hash] && [k2 hash] == [k3 hash], 1);
    check (188, [k1 isEqual: k2] * 100 + [k2 isEqual: k3] * 10 + [k3 isEqual: k1], 111);
    o = [[NSObject new] autorelease];
    b = class_createInstance (BaseClass, 0);
    check (189, [k1 isEqual: o] * 1000 + [k1 isEqual: nil] * 100 + [o isEqual: k1] * 10 + [k1 isEqual: b], 0);
    object_dispose (b);

    /* objc/mutable_append */
    m = [[NSMutableString alloc] init];
    for (i = 0; i < 40; ++i) {
        [m appendString: @"ab"];
    }
    check (190, [m length], 80);
    check (191, strncmp ([m UTF8String], "abababababababababababababababababababab", 40) == 0 &&
                strcmp ([m UTF8String] + 40, "abababababababababababababababababababab") == 0, 1);
    [m release];
    m = [[NSMutableString alloc] initWithUTF8String: "abc"];
    for (i = 0; i < 4; ++i) {
        [m appendString: m];
    }
    check (192, [m length], 48);
    check (193, strcmp ([m UTF8String], "abcabcabcabcabcabcabcabcabcabcabcabcabcabcabcabc") == 0, 1);
    [m appendString: @""];
    [m appendString: @"!"];
    check (194, strlen ([m UTF8String]) == [m length] && [m characterAtIndex: 48] == '!', 1);
    [m release];

    [pool drain];

    /* objc/string_heap: every string made below is freed by the pool's drain or a release */
    h = heap_free ();
    pool = [[NSAutoreleasePool alloc] init];
    hw = [NSString stringWithUTF8String: "hello, world"];
    [hw substringFromIndex: 3];
    [hw substringToIndex: 3];
    [hw description];
    [[[Racer new] autorelease] description];
    [Car description];
    m = [NSMutableString stringWithUTF8String: "grow"];
    for (i = 0; i < 10; ++i) {
        [m appendString: hw];
    }
    [[[[[NSString alloc] initWithUTF8String: "twice"] retain] autorelease] release];
    [pool drain];
    for (i = 0; i < 3; ++i) {
        [@"kept" retain];
    }
    for (i = 0; i < 5; ++i) {
        [@"kept" release];
    }
    check (195, heap_free () == h, 1);
    check (196, ([@"kept" retainCount] == UINT_MAX) * 10 + ([@"kept" length] == 4 &&
                strcmp ([@"kept" UTF8String], "kept") == 0), 11);

    /* objc/literal_record */
    {
        const struct cstr_layout __far *v = (const struct cstr_layout __far *) @"hello";
        check (197, v->isa == objc_getClass ("NSConstantString") && v->owners == 0 && v->length == 5, 1);
        check (198, strcmp (v->bytes, "hello") == 0 && v->bytes == [@"hello" UTF8String], 1);
    }

    /* objc/literal_shared */
    check (199, @"same" == @"same" && @"same" == same_elsewhere (), 1);
    check (200, (@"same" != @"sam") * 1000 + (@"a\0b" != @"a") * 100 + ([@"a\0b" length] == 3) * 10 +
                ([@"a\0b" characterAtIndex: 2] == 'b'), 1111);
    check (201, (@"ab" @"cd" == @"abcd") * 10 + (@"ab" "cd" == @"abcd"), 11);
    check (202, [@"\t\x41\101" length] == 3 && memcmp ([@"\t\x41\101" UTF8String], "\t\x41\101", 4) == 0, 1);
    check (203, (in_static == @"init") * 10 + (file_scope == @"init"), 11);

    /* objc/literal_modules */
    check (207, strcmp ([other_literal () UTF8String], "other") == 0 && [other_literal () length] == 5 &&
                [other_literal () isEqual: @"other"], 1);

    /* objc/description */
    pool = [[NSAutoreleasePool alloc] init];
    check (204, [[[[Racer new] autorelease] description] isEqualToString: @"Racer"], 1);
    check (205, [[Car description] isEqualToString: @"Car"] * 10 +
                [[NSObject description] isEqualToString: @"NSObject"], 11);
    hw = [NSString stringWithUTF8String: "self"];
    check (206, ([hw description] == hw) * 10 + ([@"lit" description] == @"lit"), 11);
    [pool drain];
}

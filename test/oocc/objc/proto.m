/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#187: main.c's test, the protocols from source (proto.h's), whose records the front end writes, this module's
** own copies: Square, a root adopting Polygon, which adopts Shape; Tagging, a category of Square adopting Named; and
** Cube, Square's subclass, which adopts none. Square conforms to Polygon, to Shape through it and to Named through its
** category, and Cube to none, not through its superclass (as Apple's and GNU's runtimes); Polygon conforms to Shape,
** and not the other way; @protocol (Polygon) is named so, has its selector lists, and is the same protocol, by its
** name, as sub.m's copy, at another address. A send to id<Polygon> is typed by Polygon's declaration of area:, a long
** argument and a long result, not by Ruler's, the file's first. oocc#247: @protocol (P) initializes a file-scope and
** a static variable, each the same protocol by its name. proto.c is its twin for the host's build. */

#define OBJCTEST_IMPL
#include "objctest.h"
#import "proto.h"

@interface Ruler                        /* the file's first area:, other types than Polygon's; no file implements it */
- (int) area: (int) k;
@end

@interface Square <Polygon>
@end

@interface Square (Tagging) <Named>
@end

@interface Cube : Square
@end

@implementation Square                  /* Polygon's methods and Shape's, declared by them alone */
- (int) sides { return 4; }
- (long) area: (long) k { return k * 100000L; }
+ (int) corners { return 4; }
@end

@implementation Square (Tagging)
- (int) tag { return 7; }
@end

@implementation Cube
@end

Proto proto_file = @protocol (Polygon);  /* oocc#247: a file-scope initializer's */

static int named (const char __far *a, const char *b)
/* 1 if the far string a is b */
{
    for (; *a == *b; ++a, ++b) {
        if (*a == '\0') {
            return 1;
        }
    }
    return 0;
}

static int samename (Proto a, Proto b)
/* 1 if a and b are named the same */
{
    const char __far *x = protocol_getName (a);
    const char __far *y = protocol_getName (b);

    for (; *x == *y; ++x, ++y) {
        if (*x == '\0') {
            return 1;
        }
    }
    return 0;
}

void proto (void)
{
    static Proto proto_static = @protocol (Shape);                                          /* oocc#247 */
    Class sq = objc_getClass ("Square"), cu = objc_getClass ("Cube");
    id<Polygon> q;
    Proto p;

    check (114, class_conformsToProtocol (sq, @protocol (Polygon)), 1);                    /* adopted */
    check (115, class_conformsToProtocol (sq, @protocol (Shape)), 1);                      /* through Polygon */
    check (116, class_conformsToProtocol (sq, @protocol (Named)), 1);                      /* through its category */
    check (117, class_conformsToProtocol (cu, @protocol (Polygon)) * 10 +                  /* not its superclass's */
                class_conformsToProtocol (cu, @protocol (Named)), 0);
    check (118, protocol_conformsToProtocol (@protocol (Polygon), @protocol (Shape)) * 10 +
                protocol_conformsToProtocol (@protocol (Shape), @protocol (Polygon)), 10);
    check (119, named (protocol_getName (@protocol (Polygon)), "Polygon"), 1);
    p = polygon_copy ();                                                                    /* sub.m's copy */
    check (120, p != @protocol (Polygon) && protocol_conformsToProtocol (p, @protocol (Polygon)) &&
                class_conformsToProtocol (sq, p), 1);
    p = @protocol (Polygon);
    check (121, p->isa == Nil && p->protocol_count == 1 && named (p->protocols[0]->name, "Shape") &&
                p->method_count == 1 && p->methods[0] == OBJC_SEL (area_C) &&
                p->class_method_count == 1 && p->class_methods[0] == OBJC_SEL (corners) &&
                p->optional_method_count == 1 && p->optional_methods[0] == OBJC_SEL (label) &&
                p->optional_class_method_count == 1 && p->optional_class_methods[0] == OBJC_SEL (family), 1);
    q = class_createInstance (sq, 0);
    check (122, [q area: 3] == 300000L, 1);                                                 /* typed by Polygon */
    object_dispose (q);
    check (145, samename (proto_file, @protocol (Polygon)) * 10 +                         /* initializers' */
                samename (proto_static, @protocol (Shape)), 11);
}

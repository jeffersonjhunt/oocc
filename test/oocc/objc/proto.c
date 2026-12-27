/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#187: proto.m's twin for the host's build: its methods as C functions by the names the front end gives them,
** and the records it writes for them (spec/abi-65816.md section 14), as C data, with a second copy of Polygon's, for
** sub.c's polygon_copy; host.c's tables list its classes and its category. The send to id<Polygon> is a call through
** objc_msg_lookup, by Polygon's prototype. */

#include <string.h>
#include "objctest.h"

long _i_Square_area_C (id self, SEL _cmd, long k);
int _i_Square_sides (id self, SEL _cmd);
int _c_Square_corners (Class self, SEL _cmd);
int _i_Square_Tagging_tag (id self, SEL _cmd);

int _i_Square_sides (id self, SEL _cmd) { (void) self; (void) _cmd; return 4; }
long _i_Square_area_C (id self, SEL _cmd, long k) { (void) self; (void) _cmd; return k * 100000L; }
int _c_Square_corners (Class self, SEL _cmd) { (void) self; (void) _cmd; return 4; }
int _i_Square_Tagging_tag (id self, SEL _cmd) { (void) self; (void) _cmd; return 7; }

extern const struct objc_class SquareMeta, Square, CubeMeta, Cube;

static struct objc_class_state squarestate = { 0, &Square, 0 };
static struct objc_class_state cubestate = { 0, &Cube, 0 };
static struct objc_category_state taggingstate;

static const struct objc_method squareim[] = {
    { SEL_sides, (IMP) _i_Square_sides }, { SEL_area_C, (IMP) _i_Square_area_C }
};
static const struct objc_method squarecm[] = { { SEL_corners, (IMP) _c_Square_corners } };
static const struct objc_method taggingim[] = { { SEL_tag, (IMP) _i_Square_Tagging_tag } };

static const struct objc_protocol Shape, Polygon, Named;
static const SEL shapem[] = { SEL_sides };
static const SEL polygonm[] = { SEL_area_C }, polygoncm[] = { SEL_corners }, polygonom[] = { SEL_label },
                 polygonocm[] = { SEL_family };
static const SEL namedm[] = { SEL_tag };
static const Proto polygonprotos[] = { &Shape }, squareprotos[] = { &Polygon }, taggingprotos[] = { &Named };
static const struct objc_protocol Shape = { Nil, "Shape", 0, 0, shapem, 1, 0, 0, 0, 0, 0, 0, 42, 0 };
static const struct objc_protocol Polygon = {
    Nil, "Polygon", polygonprotos, 1, polygonm, 1, polygoncm, 1, polygonom, 1, polygonocm, 1, 42, 0
};
static const struct objc_protocol Named = { Nil, "Named", 0, 0, namedm, 1, 0, 0, 0, 0, 0, 0, 42, 0 };
static const struct objc_protocol PolygonCopy = {
    Nil, "Polygon", polygonprotos, 1, polygonm, 1, polygoncm, 1, polygonom, 1, polygonocm, 1, 42, 0
};
const Proto host_polygon_copy = &PolygonCopy;

const struct objc_class SquareMeta = { &SquareMeta, &Square, "Square", squarecm, 1, 0, &squarestate, 0, 0 };
const struct objc_class Square = {
    &SquareMeta, Nil, "Square", squareim, 2, sizeof (struct objc_object), &squarestate, squareprotos, 1
};
const struct objc_class CubeMeta = { &SquareMeta, &SquareMeta, "Cube", 0, 0, 0, &cubestate, 0, 0 };
const struct objc_class Cube = { &CubeMeta, &Square, "Cube", 0, 0, sizeof (struct objc_object), &cubestate, 0, 0 };
const struct objc_category Square_Tagging = {
    &Square, "Tagging", taggingim, 1, 0, 0, &taggingstate, taggingprotos, 1
};

Proto proto_file = &Polygon;

static int named (const char *a, const char *b)
{
    return strcmp (a, b) == 0;
}

static int samename (Proto a, Proto b)
{
    return strcmp (protocol_getName (a), protocol_getName (b)) == 0;
}

void proto (void)
{
    static Proto proto_static = &Shape;
    Class sq = objc_getClass ("Square"), cu = objc_getClass ("Cube");
    id q;
    Proto p;

    check (114, class_conformsToProtocol (sq, &Polygon), 1);
    check (115, class_conformsToProtocol (sq, &Shape), 1);
    check (116, class_conformsToProtocol (sq, &Named), 1);
    check (117, class_conformsToProtocol (cu, &Polygon) * 10 + class_conformsToProtocol (cu, &Named), 0);
    check (118, protocol_conformsToProtocol (&Polygon, &Shape) * 10 + protocol_conformsToProtocol (&Shape, &Polygon),
           10);
    check (119, named (protocol_getName (&Polygon), "Polygon"), 1);
    p = polygon_copy ();
    check (120, p != &Polygon && protocol_conformsToProtocol (p, &Polygon) && class_conformsToProtocol (sq, p), 1);
    p = &Polygon;
    check (121, p->isa == Nil && p->protocol_count == 1 && named (p->protocols[0]->name, "Shape") &&
                p->method_count == 1 && p->methods[0] == OBJC_SEL (area_C) &&
                p->class_method_count == 1 && p->class_methods[0] == OBJC_SEL (corners) &&
                p->optional_method_count == 1 && p->optional_methods[0] == OBJC_SEL (label) &&
                p->optional_class_method_count == 1 && p->optional_class_methods[0] == OBJC_SEL (family), 1);
    q = class_createInstance (sq, 0);
    check (122, ((long (*) (id, SEL, long)) objc_msg_lookup (q, OBJC_SEL (area_C))) (q, OBJC_SEL (area_C), 3) ==
                300000L, 1);
    object_dispose (q);
    check (123, samename (proto_file, &Polygon) * 10 + samename (proto_static, &Shape), 11);
}

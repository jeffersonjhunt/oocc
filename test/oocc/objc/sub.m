/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0's groundwork (oocc#118): main.c's test, its second module: the methods of a category of Base, Extra, which
** adds triple: and +version: and replaces Base's kind:, and (oocc#183) its +load. oocc#187: from source, the front end
** writing its records, and its protocols' (Tripling and Root, this module's own copies); and a second module's copies
** of Root (api.c's checks 86 to 89) and of proto.m's Polygon. sub.c is its twin for the host's build. */

#define OBJCTEST_IMPL
#include "objctest.h"
#import "classes.h"
#import "proto.h"

@implementation Base (Extra)
- (int) kind: (int) x { return 20 + x; }
- (int) triple: (int) x { return 3 * x; }
+ (int) version: (int) x { return 7 + x; }
+ (void) load
{
    load_seq = load_seq * 10 + 3;
    load_inits += base_inits + other_inits;
    load_wrong += self != BaseClass;
}
@end

Proto root_copy (void) { return @protocol (Root); }
Proto polygon_copy (void) { return @protocol (Polygon); }

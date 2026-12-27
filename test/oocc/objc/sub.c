/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#187: sub.m's twin for the host's build, its methods as C functions by the names the front end gives a
** category's (spec/abi-65816.md section 14), whose records host.c writes; and the second copies of Root and Polygon,
** host.c's and proto.c's. */

#include "objctest.h"

int _i_Base_Extra_kind_C (id self, SEL _cmd, int x) { (void) self; (void) _cmd; return 20 + x; }
int _i_Base_Extra_triple_C (id self, SEL _cmd, int x) { (void) self; (void) _cmd; return 3 * x; }
int _c_Base_Extra_version_C (Class self, SEL _cmd, int x) { (void) self; (void) _cmd; return 7 + x; }
void _c_Base_Extra_load (Class self, SEL _cmd)
{
    (void) _cmd;
    load_seq = load_seq * 10 + 3;
    load_inits += base_inits + other_inits;
    load_wrong += self != BaseClass;
}

Proto root_copy (void) { return host_root_copy; }
Proto polygon_copy (void) { return host_polygon_copy; }

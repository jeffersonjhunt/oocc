/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0's groundwork (oocc#118): <objc/objc.h> for the host's build of main.c and sub.c (host.c): the same records,
** with no __far, and the selectors numbers of its own, as ld65 would give them. */

#ifndef HOST_H
#define HOST_H

#define __far
#include <objc/objc.h>

#undef OBJC_SELECTOR
#undef OBJC_SEL
enum {
    SEL_add_C = 8, SEL_count_C = 16, SEL_initialize = 24, SEL_kind_C = 32, SEL_load = 40, SEL_point_C = 48,
    SEL_sum_C = 56, SEL_triple_C = 64, SEL_twice_C = 72, SEL_version_C = 80
};
#define OBJC_SELECTOR(m)        extern int objc_unused_##m
#define OBJC_SEL(m)             ((SEL) SEL_##m)

#endif

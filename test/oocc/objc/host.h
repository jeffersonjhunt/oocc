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
    SEL_add_C = 8, SEL_area_C = 16, SEL_corners = 24, SEL_count_C = 32, SEL_doesNotRecognizeSelector_C = 40,
    SEL_family = 48, SEL_initialize = 56, SEL_kind_C = 64, SEL_label = 72, SEL_load = 80, SEL_point_C = 88,
    SEL_sides = 96, SEL_sum_C = 104, SEL_tag = 112, SEL_triple_C = 120, SEL_twice_C = 128, SEL_version_C = 136,
    SEL_COUNT = 17      /* as ld65's __OBJC_SELCOUNT__ */
};
#define OBJC_SELECTOR(m)        extern int objc_unused_##m
#define OBJC_SEL(m)             ((SEL) SEL_##m)

#endif

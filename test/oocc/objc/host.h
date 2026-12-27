/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0's groundwork (oocc#118): <objc/objc.h> for the host's build of main.c and sub.c (host.c): the same records,
** with no __far, and the selectors numbers of its own, as ld65 would give them: every selector the program links,
** NSObject's and NSAutoreleasePool's among them (oocc#188), in the order of their names. */

#ifndef HOST_H
#define HOST_H

#define __far
#include <objc/objc.h>

#undef OBJC_SELECTOR
#undef OBJC_SEL
enum {
    SEL_add_C = 8, SEL_addObject_C = 16, SEL_alloc = 24, SEL_area_C = 32, SEL_autorelease = 40, SEL_class = 48,
    SEL_conformsToProtocol_C = 56, SEL_corners = 64, SEL_count_C = 72, SEL_dealloc = 80,
    SEL_doesNotRecognizeSelector_C = 88, SEL_doors = 96, SEL_drain = 104, SEL_echo_C = 112, SEL_family = 120,
    SEL_hash = 128, SEL_init = 136, SEL_initialize = 144, SEL_isEqual_C = 152, SEL_isKindOfClass_C = 160,
    SEL_isMemberOfClass_C = 168, SEL_kind_C = 176, SEL_label = 184, SEL_load = 192, SEL_made = 200, SEL_me = 208,
    SEL_new = 216, SEL_performSelector_C = 224, SEL_performSelector_CwithObject_C = 232, SEL_point_C = 240,
    SEL_release = 248, SEL_respondsToSelector_C = 256, SEL_retain = 264, SEL_retainCount = 272, SEL_sides = 280,
    SEL_sum_C = 288, SEL_superclass = 296, SEL_tag = 304, SEL_triple_C = 312, SEL_twice_C = 320,
    SEL_version_C = 328, SEL_wheels = 336,
    SEL_COUNT = 42      /* as ld65's __OBJC_SELCOUNT__ */
};
#define OBJC_SELECTOR(m)        extern int objc_unused_##m
#define OBJC_SEL(m)             ((SEL) SEL_##m)

#endif

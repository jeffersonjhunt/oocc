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
    SEL_add_C = 8, SEL_count_C = 16, SEL_doesNotRecognizeSelector_C = 24, SEL_initialize = 32, SEL_kind_C = 40,
    SEL_load = 48, SEL_point_C = 56, SEL_sum_C = 64, SEL_triple_C = 72, SEL_twice_C = 80, SEL_version_C = 88,
    SEL_COUNT = 11      /* as ld65's __OBJC_SELCOUNT__ */
};
#define OBJC_SELECTOR(m)        extern int objc_unused_##m
#define OBJC_SEL(m)             ((SEL) SEL_##m)

#endif

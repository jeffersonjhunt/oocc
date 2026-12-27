/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#249: instancetype.m's twin for the host's build, its checks, each send a call through objc_msg_lookup (ns.h's
** SEND), on nsobject.c's Vehicle, Car and Racer and foundation.c's NSObject. */

#include "objctest.h"
#include "ns.h"

extern const struct objc_class Car, Racer;

static id made (const struct objc_class *cls)
{
    id o = SEND (id, cls, alloc);

    return SEND (id, o, init);
}

void itype (void)
{
    long h = heap_free ();
    id c = made (&Car), r = SEND (id, &Racer, new), v = made (&Car), o = made (&Racer), t, u;

    t = made (&Car);
    t = SEND (id, t, me);
    check (159, SEND (int, c, doors) * 10 + SEND (int, c, made), 41);
    check (160, (SEND (Class, r, class) == SEND (Class, &Racer, class)) * 100 + SEND (int, r, doors) * 10 +
                SEND (int, r, made), 141);
    check (161, (int) SEND1 (BOOL, v, isMemberOfClass_C, Class, (Class) &Car) * 10 +
                (int) SEND1 (BOOL, o, isMemberOfClass_C, Class, (Class) &Racer), 11);
    u = SEND (id, t, me);
    check (162, SEND (int, t, doors) * 10 + SEND (int, u, made), 41);
    SEND (void, c, release);
    SEND (void, r, release);
    SEND (void, v, release);
    SEND (void, o, release);
    SEND (void, t, release);
    check (163, heap_free () == h, 1);
}

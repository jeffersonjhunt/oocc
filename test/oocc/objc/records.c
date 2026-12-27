/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#186, objc/records_match: the class records the front end writes for base.m and asub.m must be the ones
** baseclass.s and subclass.s wrote by hand before it (oldrecords.s, expected data only), field by field: a pointer to
** a record the counterpart of the old one's (or both 0), the names the same strings, each method list's selectors and
** methods the same, in order, the sizes and counts the same, the protocol lists the same protocols; and a class and
** its metaclass sharing their name and their state, as the old ones do. A state's flags and categories are the
** runtime's by main() (+load and the categories linked), so only its class is compared. A program of its own, linked
** with main.c (built with OBJC_ABORT, for what the methods use but not its main()), sub.c, api.c and the records; it
** says each record that differs (its index in the lists) and the fields (a bit each, in the order compared), and exits
** with how many differ. */

#include <stdio.h>
#include "objctest.h"

#define RECORDS 8

/* oldrecords.s's: the front end's records and the old ones, each metaclass then its class */
extern const Class records_new[RECORDS], records_old[RECORDS];

static Class counterpart (Class old)
/* The front end's record for the old one, Nil for Nil; 0 if it is none of them */
{
    unsigned i;

    if (old == Nil) {
        return Nil;
    }
    for (i = 0; i < RECORDS; ++i) {
        if (records_old[i] == old) {
            return records_new[i];
        }
    }
    return 0;
}

static int samename (const char __far *a, const char __far *b)
/* 1 if the far strings a and b are the same */
{
    for (; *a == *b; ++a, ++b) {
        if (*a == '\0') {
            return 1;
        }
    }
    return 0;
}

static int samemethods (Method a, Method b, unsigned n)
/* 1 if the method lists a and b, of n each, are the same (both 0 when n is) */
{
    if (n == 0) {
        return a == 0 && b == 0;
    }
    if (a == 0 || b == 0) {
        return 0;
    }
    for (; n != 0; --n, ++a, ++b) {
        if (a->sel != b->sel || a->imp != b->imp) {
            return 0;
        }
    }
    return 1;
}

static int sameprotos (const Proto __far *a, const Proto __far *b, unsigned n)
/* 1 if the protocol lists a and b, of n each, are the same (both 0 when n is) */
{
    if (n == 0) {
        return a == 0 && b == 0;
    }
    if (a == 0 || b == 0) {
        return 0;
    }
    for (; n != 0; --n, ++a, ++b) {
        if (*a != *b) {
            return 0;
        }
    }
    return 1;
}

int main (void)
{
    unsigned i, bad = 0;

    for (i = 0; i < RECORDS; ++i) {
        Class n = records_new[i], o = records_old[i];
        Class np = records_new[i ^ 1], op = records_old[i ^ 1];   /* its class, or its metaclass */
        unsigned f = 0;

        f |= (n->isa != counterpart (o->isa)) << 0;
        f |= (n->super_class != counterpart (o->super_class)) << 1;
        f |= !samename (n->name, o->name) << 2;
        f |= ((n->name == np->name) != (o->name == op->name)) << 3;
        f |= (n->method_count != o->method_count ||
              !samemethods (n->methods, o->methods, o->method_count)) << 4;
        f |= (n->instance_size != o->instance_size) << 5;
        f |= (n->state->cls != counterpart (o->state->cls) || (n->state == np->state) != (o->state == op->state)) << 6;
        f |= (n->protocol_count != o->protocol_count ||
              !sameprotos (n->protocols, o->protocols, o->protocol_count)) << 7;
        if (f != 0) {
            printf ("record %u: fields %02x differ\n", i, f);
            ++bad;
        }
    }
    printf ("%u records, %u differ\n", RECORDS, bad);
    return bad;
}

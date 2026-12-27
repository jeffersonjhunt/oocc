/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#186, objc/records_match: the class records the front end writes for base.m and asub.m must be the ones
** baseclass.s and subclass.s wrote by hand before it (oldrecords.s, expected data only), field by field: a pointer to
** a record the counterpart of the old one's (or both 0), the names the same strings, each method list's selectors and
** methods the same, in order, the sizes and counts the same, the protocol lists the same protocols; and a class and
** its metaclass sharing their name and their state, as the old ones do. A state's flags and categories are the
** runtime's by main() (+load and the categories linked), so only its class is compared. oocc#187: and the category
** records the front end writes for base.m and sub.m, and the protocol records the classes and categories point to
** (each module's own copy), the ones written by hand before it, field by field the same way: a protocol's name, the
** protocols it adopts (compared alike), its four selector lists, its size and its flags; a category's class, name,
** method lists, state (one of its own) and protocols. A program of its own, linked with main.c (built with OBJC_ABORT,
** for what the methods use but not its main()), sub.m, api.c and the records; it says each record that differs (its
** index in the lists, or a protocol's name) and the fields (a bit each, in the order compared), and exits with how
** many differ. */

#include <stdio.h>
#include "objctest.h"

#define RECORDS 8
#define CATEGORIES 2

/* oldrecords.s's: the front end's records and the old ones, each metaclass then its class; and the categories' */
extern const Class records_new[RECORDS], records_old[RECORDS];
typedef const struct objc_category __far *Category;
extern const Category categories_new[CATEGORIES], categories_old[CATEGORIES];

static unsigned bad;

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

static int samesels (const SEL __far *a, const SEL __far *b, unsigned n)
/* 1 if the selector lists a and b, of n each, are the same (both 0 when n is) */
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

static int sameprotos (const Proto __far *a, const Proto __far *b, unsigned n);

static int sameproto (Proto n, Proto o)
/* 1 if the front end's protocol record n is the old one o, field by field; if not, it says which (oocc#187) */
{
    unsigned f = 0;

    f |= (n->isa != o->isa) << 0;
    f |= !samename (n->name, o->name) << 1;
    f |= (n->protocol_count != o->protocol_count || !sameprotos (n->protocols, o->protocols, o->protocol_count)) << 2;
    f |= (n->method_count != o->method_count || !samesels (n->methods, o->methods, o->method_count)) << 3;
    f |= (n->class_method_count != o->class_method_count ||
          !samesels (n->class_methods, o->class_methods, o->class_method_count)) << 4;
    f |= (n->optional_method_count != o->optional_method_count ||
          !samesels (n->optional_methods, o->optional_methods, o->optional_method_count)) << 5;
    f |= (n->optional_class_method_count != o->optional_class_method_count ||
          !samesels (n->optional_class_methods, o->optional_class_methods, o->optional_class_method_count)) << 6;
    f |= (n->size != o->size || n->flags != o->flags) << 7;
    if (f != 0) {
        const char __far *c;

        printf ("protocol ");
        for (c = o->name; *c != '\0'; ++c) {
            putchar (*c);
        }
        printf (": fields %02x differ\n", f);
        ++bad;
    }
    return f == 0;
}

static int sameprotos (const Proto __far *a, const Proto __far *b, unsigned n)
/* 1 if the protocol lists a (the front end's) and b (the old), of n each, are the same protocols, each record as the
** old one (both 0 when n is) */
{
    int same = 1;

    if (n == 0) {
        return a == 0 && b == 0;
    }
    if (a == 0 || b == 0) {
        return 0;
    }
    for (; n != 0; --n, ++a, ++b) {
        same &= sameproto (*a, *b);
    }
    return same;
}

int main (void)
{
    unsigned i;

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
    for (i = 0; i < CATEGORIES; ++i) {
        Category n = categories_new[i], o = categories_old[i];
        unsigned f = 0;

        f |= (n->cls != counterpart (o->cls)) << 0;
        f |= !samename (n->name, o->name) << 1;
        f |= (n->method_count != o->method_count || !samemethods (n->methods, o->methods, o->method_count)) << 2;
        f |= (n->class_method_count != o->class_method_count ||
              !samemethods (n->class_methods, o->class_methods, o->class_method_count)) << 3;
        f |= (n->state == 0 || n->state == o->state) << 4;
        f |= (n->protocol_count != o->protocol_count ||
              !sameprotos (n->protocols, o->protocols, o->protocol_count)) << 5;
        if (f != 0) {
            printf ("category %u: fields %02x differ\n", i, f);
            ++bad;
        }
    }
    printf ("%u records and %u categories, %u differ\n", RECORDS, CATEGORIES, bad);
    return bad;
}

/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0's groundwork (oocc#118): the host's build of main.c and sub.c. baseclass.s's and subclass.s's classes as C
** data, laid out by <objc/objc.h>, and a runtime in C that finds a method as libsrc/objc/lookup.c does (at each
** class, its categories' methods first, then its own, then up; +initialize first, once a class), with no cache.
** The categories are linked by a constructor, as the runtime's are, which then sends +load as libsrc/objc/load.c does
** (oocc#183): each class's own, a superclass's first, then each category's, in the order the target's tables have; it
** runs before main.c's constructor, as the runtime's (priority 32) runs before C's. The protocols are baseclass.s's and
** subclass.s's. */

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include "objctest.h"

extern const struct objc_class BaseMeta, Base, OtherMeta, Other, SubMeta, Sub, PlainMeta, Plain;

static struct objc_class_state basestate = { 0, &Base, 0 };
static struct objc_class_state otherstate = { 0, &Other, 0 };
static struct objc_class_state substate = { 0, &Sub, 0 };
static struct objc_class_state plainstate = { 0, &Plain, 0 };
static struct objc_category_state extrastate, latestate;

static const struct objc_method basecm[] = {
    { SEL_initialize, (IMP) base_initialize }, { SEL_count_C, (IMP) base_count }, { SEL_load, (IMP) base_load }
};
static const struct objc_method baseim[] = {
    { SEL_add_C, (IMP) base_add }, { SEL_kind_C, (IMP) base_kind }, { SEL_sum_C, (IMP) base_sum },
    { SEL_point_C, (IMP) base_point }
};
static const struct objc_method othercm[] = { { SEL_initialize, (IMP) other_initialize } };
static const struct objc_method otherim[] = { { SEL_add_C, (IMP) other_add } };
static const struct objc_method subim[] = {
    { SEL_add_C, (IMP) sub_add }, { SEL_twice_C, (IMP) sub_twice }, { SEL_point_C, (IMP) sub_point }
};
static const struct objc_method extraim[] = { { SEL_kind_C, (IMP) extra_kind }, { SEL_triple_C, (IMP) extra_triple } };
static const struct objc_method subcm[] = { { SEL_load, (IMP) sub_load } };
static const struct objc_method extracm[] = { { SEL_version_C, (IMP) extra_version }, { SEL_load, (IMP) extra_load } };
static const struct objc_method latecm[] = { { SEL_load, (IMP) late_load } };

static const struct objc_protocol Root, Adding, Tripling;
static const SEL rootm[] = { SEL_kind_C };
static const SEL addingm[] = { SEL_add_C }, addingcm[] = { SEL_count_C }, addingom[] = { SEL_sum_C },
                 addingocm[] = { SEL_version_C };
static const SEL triplingm[] = { SEL_triple_C };
static const Proto addingprotos[] = { &Root };
static const Proto baseprotos[] = { &Adding }, otherprotos[] = { &Root }, extraprotos[] = { &Tripling, &Root };
static const struct objc_protocol Root = { Nil, "Root", 0, 0, rootm, 1, 0, 0, 0, 0, 0, 0, 42, 0 };
static const struct objc_protocol Adding = {
    Nil, "Adding", addingprotos, 1, addingm, 1, addingcm, 1, addingom, 1, addingocm, 1, 42, 0
};
static const struct objc_protocol Tripling = { Nil, "Tripling", 0, 0, triplingm, 1, 0, 0, 0, 0, 0, 0, 42, 0 };

const struct objc_class BaseMeta = { &BaseMeta, Nil, "Base", basecm, 3, 0, &basestate, 0, 0 };
const struct objc_class Base = { &BaseMeta, Nil, "Base", baseim, 4, 4, &basestate, baseprotos, 1 };
const struct objc_class OtherMeta = { &OtherMeta, Nil, "Other", othercm, 1, 0, &otherstate, 0, 0 };
const struct objc_class Other = { &OtherMeta, Nil, "Other", otherim, 1, 4, &otherstate, otherprotos, 1 };
const struct objc_class SubMeta = { &BaseMeta, &BaseMeta, "Sub", subcm, 1, 0, &substate, 0, 0 };
const struct objc_class Sub = { &SubMeta, &Base, "Sub", subim, 3, 4, &substate, 0, 0 };
const struct objc_class PlainMeta = { &BaseMeta, &BaseMeta, "Plain", 0, 0, 0, &plainstate, 0, 0 };
const struct objc_class Plain = { &PlainMeta, &Base, "Plain", 0, 0, 4, &plainstate, 0, 0 };
static const struct objc_category Base_Extra = {
    &Base, "Extra", extraim, 2, extracm, 2, &extrastate, extraprotos, 2
};
static const struct objc_category Other_Late = { &Other, "Late", 0, 0, latecm, 1, &latestate, 0, 0 };

const Class BaseClass = &Base, SubClass = &Sub, OtherClass = &Other;
const Proto RootProtocol = &Root, AddingProtocol = &Adding, TriplingProtocol = &Tripling;

/* In the order of the target's tables: ld65 sorts by priority, then by name, both increasing (src/ld65/condes.c);
** subclass.s gives Sub and Plain priority 1, the others 7, so two subclasses come before their superclass, whose
** +load must still be sent first
*/
static const Class classes[] = { &Plain, &Sub, &Base, &Other };
static const struct objc_category *const categories[] = { &Base_Extra, &Other_Late };
static const char *const names[] = {
    0, "add:", "count:", "initialize", "kind:", "load", "point:", "sum:", "triple:", "twice:", "version:"
};

static IMP search (const struct objc_method *m, unsigned n, SEL sel)
{
    for (; n != 0; --n, ++m) {
        if (m->sel == sel) {
            return m->imp;
        }
    }
    return 0;
}

static void load (Class cls)
{
    IMP imp;

    if (cls->state->flags & OBJC_LOADED) {
        return;
    }
    cls->state->flags |= OBJC_LOADED;
    if (cls->super_class != Nil) {
        load (cls->super_class);
    }
    if ((imp = search (cls->isa->methods, cls->isa->method_count, SEL_load)) != 0) {
        ((void (*) (Class, SEL)) imp) (cls, SEL_load);
    }
}

__attribute__ ((constructor (101))) static void link (void)
{
    unsigned n;
    IMP imp;

    for (n = 0; n < sizeof categories / sizeof categories[0]; ++n) {
        categories[n]->state->next = categories[n]->cls->state->categories;
        categories[n]->cls->state->categories = categories[n];
    }
    for (n = 0; n < sizeof classes / sizeof classes[0]; ++n) {
        load (classes[n]);
    }
    for (n = 0; n < sizeof categories / sizeof categories[0]; ++n) {
        imp = search (categories[n]->class_methods, categories[n]->class_method_count, SEL_load);
        if (imp != 0) {
            ((void (*) (Class, SEL)) imp) (categories[n]->cls, SEL_load);
        }
    }
}

static IMP find (Class cls, SEL sel)
{
    const struct objc_category *c;
    IMP imp;

    for (; cls != Nil; cls = cls->super_class) {
        for (c = cls->state->categories; c != 0; c = c->state->next) {
            imp = cls->state->cls == cls ? search (c->methods, c->method_count, sel) :
                                           search (c->class_methods, c->class_method_count, sel);
            if (imp != 0) {
                return imp;
            }
        }
        if ((imp = search (cls->methods, cls->method_count, sel)) != 0) {
            return imp;
        }
    }
    return 0;
}

static void initialize (Class cls)
{
    IMP imp;

    if (cls->state->flags & OBJC_INITIALIZED) {
        return;
    }
    cls->state->flags |= OBJC_INITIALIZED;
    if (cls->super_class != Nil) {
        initialize (cls->super_class);
    }
    if ((imp = find (cls->isa, SEL_initialize)) != 0) {
        ((void (*) (Class, SEL)) imp) (cls, SEL_initialize);
    }
}

static IMP lookup (Class cls, SEL sel)
{
    IMP imp;

    initialize (cls->state->cls);
    if ((imp = find (cls, sel)) == 0) {
        fprintf (stderr, "objc: %s doesn't respond to %s\n", cls->name, sel_getName (sel));
        abort ();
    }
    return imp;
}

int _objc_msgSend (id self, SEL sel, int x)
{
    return self == nil ? 0 : ((int (*) (id, SEL, int)) lookup (self->isa, sel)) (self, sel, x);
}

struct pt send_point (id self, SEL sel, int k)
{
    return ((struct pt (*) (id, SEL, int)) lookup (self->isa, sel)) (self, sel, k);
}

int send_sum (id self, SEL sel, int n, ...)
{
    va_list ap;
    int a[4] = { 0, 0, 0, 0 };
    int i;

    va_start (ap, n);
    for (i = 0; i < n && i < 4; ++i) {
        a[i] = va_arg (ap, int);
    }
    va_end (ap);
    return ((int (*) (id, SEL, int, ...)) lookup (self->isa, sel)) (self, sel, n, a[0], a[1], a[2], a[3]);
}

int super_add (id self, SEL sel, int x)
{
    return ((int (*) (id, SEL, int)) lookup (&Base, sel)) (self, sel, x);
}

struct pt super_point (id self, SEL sel, int k)
{
    return ((struct pt (*) (id, SEL, int)) lookup (&Base, sel)) (self, sel, k);
}

void _objc_flush (void)
{
}

const char *sel_getName (SEL sel)
{
    return names[sel / 8];
}

Class objc_getClass (const char *name)
{
    unsigned n;

    for (n = 0; n < sizeof classes / sizeof classes[0]; ++n) {
        if (strcmp (classes[n]->name, name) == 0) {
            return classes[n];
        }
    }
    return Nil;
}

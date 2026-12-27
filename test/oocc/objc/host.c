/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0's groundwork (oocc#118): the host's build of main.c and api.c, with base.c, asub.c and sub.c (base.m's,
** asub.m's and sub.m's twins) and proto.c (proto.m's, with its records). The records of the classes, the categories
** and the protocols, the front end's from base.m, asub.m and sub.m (oocc#186, oocc#187), as C data, laid out by
** <objc/objc.h>, one copy of each protocol's and a second of Root's (another module's), and the ld65 tables of
** classes and categories, proto.c's among them; and a runtime in C that finds a method as
** libsrc/objc/lookup.c does (at each class, its categories' methods first, then its own, then up; +initialize first,
** once a class), with no cache. The categories are linked by a constructor, as the runtime's are, which then sends
** +load as libsrc/objc/load.c does (oocc#183): each class's own, a superclass's first, then each category's, in the
** order the target's tables have; it runs before main.c's constructor, as the runtime's (priority 32) runs before
** C's. And (oocc#184) the object API, as libsrc/objc/'s members do
** it: a method an object lacks sends doesNotRecognizeSelector: if its class has one, else says so and aborts;
** selectors made at run time are numbered on from the table's. oocc#188: and foundation.c's classes, NSObject's and
** NSAutoreleasePool's, and nsobject.c's and refcount.c's, in its tables. */

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include "objctest.h"

extern const struct objc_class BaseMeta, Base, OtherMeta, Other, ASubMeta, ASub, PlainMeta, Plain;
extern const struct objc_class CounterMeta, Counter, TallyMeta, Tally;
extern const struct objc_class Square, Cube;           /* proto.c's (oocc#187) */
extern const struct objc_category Square_Tagging;
extern const struct objc_class NSObject, NSAutoreleasePool;    /* foundation.c's (oocc#188) */
extern const struct objc_class Car, Racer, Tracked, Vehicle;   /* nsobject.c's and refcount.c's */
extern const struct objc_category Vehicle_Wheels;

static struct objc_class_state basestate = { 0, &Base, 0 };
static struct objc_class_state otherstate = { 0, &Other, 0 };
static struct objc_class_state substate = { 0, &ASub, 0 };
static struct objc_class_state plainstate = { 0, &Plain, 0 };
static struct objc_class_state counterstate = { 0, &Counter, 0 };
static struct objc_class_state tallystate = { 0, &Tally, 0 };
static struct objc_category_state extrastate, latestate;

static const struct objc_method basecm[] = {
    { SEL_initialize, (IMP) _c_Base_initialize }, { SEL_count_C, (IMP) _c_Base_count_C },
    { SEL_load, (IMP) _c_Base_load }
};
static const struct objc_method baseim[] = {
    { SEL_add_C, (IMP) _i_Base_add_C }, { SEL_kind_C, (IMP) _i_Base_kind_C }, { SEL_sum_C, (IMP) _i_Base_sum_C },
    { SEL_point_C, (IMP) _i_Base_point_C }
};
static const struct objc_method othercm[] = { { SEL_initialize, (IMP) _c_Other_initialize } };
static const struct objc_method otherim[] = {
    { SEL_add_C, (IMP) _i_Other_add_C }, { SEL_doesNotRecognizeSelector_C, (IMP) _i_Other_doesNotRecognizeSelector_C },
    { SEL_kind_C, (IMP) _i_Other_kind_C }
};
static const struct objc_method subim[] = {
    { SEL_add_C, (IMP) _i_ASub_add_C }, { SEL_twice_C, (IMP) _i_ASub_twice_C }, { SEL_point_C, (IMP) _i_ASub_point_C }
};
static const struct objc_method extraim[] = {
    { SEL_kind_C, (IMP) _i_Base_Extra_kind_C }, { SEL_triple_C, (IMP) _i_Base_Extra_triple_C }
};
static const struct objc_method subcm[] = { { SEL_load, (IMP) _c_ASub_load }, { SEL_twice_C, (IMP) _c_ASub_twice_C } };
static const struct objc_method extracm[] = {
    { SEL_version_C, (IMP) _c_Base_Extra_version_C }, { SEL_load, (IMP) _c_Base_Extra_load }
};
static const struct objc_method latecm[] = { { SEL_load, (IMP) _c_Other_Late_load } };
static const struct objc_method counterim[] = {
    { SEL_add_C, (IMP) _i_Counter_add_C }, { SEL_kind_C, (IMP) _i_Counter_kind_C }
};
static const struct objc_method tallyim[] = { { SEL_add_C, (IMP) _i_Tally_add_C } };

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
static const struct objc_protocol RootCopy = { Nil, "Root", 0, 0, rootm, 1, 0, 0, 0, 0, 0, 0, 42, 0 };

const struct objc_class BaseMeta = { &BaseMeta, &Base, "Base", basecm, 3, 0, &basestate, 0, 0 };
const struct objc_class Base = { &BaseMeta, Nil, "Base", baseim, 4, 4, &basestate, baseprotos, 1 };
const struct objc_class OtherMeta = { &OtherMeta, &Other, "Other", othercm, 1, 0, &otherstate, 0, 0 };
const struct objc_class Other = { &OtherMeta, Nil, "Other", otherim, 3, 4, &otherstate, otherprotos, 1 };
const struct objc_class ASubMeta = { &BaseMeta, &BaseMeta, "ASub", subcm, 2, 0, &substate, 0, 0 };
const struct objc_class ASub = { &ASubMeta, &Base, "ASub", subim, 3, 4, &substate, 0, 0 };
const struct objc_class PlainMeta = { &BaseMeta, &BaseMeta, "Plain", 0, 0, 0, &plainstate, 0, 0 };
const struct objc_class Plain = { &PlainMeta, &Base, "Plain", 0, 0, 4, &plainstate, 0, 0 };
const struct objc_class CounterMeta = { &BaseMeta, &BaseMeta, "Counter", 0, 0, 0, &counterstate, 0, 0 };
const struct objc_class Counter = {
    &CounterMeta, &Base, "Counter", counterim, 2, sizeof (struct counter_layout), &counterstate, 0, 0
};
const struct objc_class TallyMeta = { &BaseMeta, &CounterMeta, "Tally", 0, 0, 0, &tallystate, 0, 0 };
const struct objc_class Tally = {
    &TallyMeta, &Counter, "Tally", tallyim, 1, sizeof (struct tally_layout), &tallystate, 0, 0
};
static const struct objc_category Base_Extra = {
    &Base, "Extra", extraim, 2, extracm, 2, &extrastate, extraprotos, 2
};
static const struct objc_category Other_Late = { &Other, "Late", 0, 0, latecm, 1, &latestate, 0, 0 };

const Class BaseClass = &Base, SubClass = &ASub, OtherClass = &Other, PlainClass = &Plain;
const Class CounterClass = &Counter, TallyClass = &Tally;
const Proto RootProtocol = &Root, AddingProtocol = &Adding, TriplingProtocol = &Tripling, host_root_copy = &RootCopy;

/* In the order of the target's tables: ld65 sorts by priority, then by name, both increasing (src/ld65/condes.c);
** each class is at priority 7, the front end's, so ASub, by its name, comes before its superclass, whose +load must
** still be sent first (oocc#186)
*/
static const Class classes[] = {
    &ASub, &Base, &Car, &Counter, &Cube, &NSAutoreleasePool, &NSObject, &Other, &Plain, &Racer, &Square, &Tally,
    &Tracked, &Vehicle
};
static const struct objc_category *const categories[] = {
    &Base_Extra, &Other_Late, &Square_Tagging, &Vehicle_Wheels
};
static const char *const names[] = {
    0, "add:", "addObject:", "alloc", "area:", "autorelease", "class", "conformsToProtocol:", "corners", "count:",
    "dealloc", "doesNotRecognizeSelector:", "doors", "drain", "echo:", "family", "hash", "init", "initialize",
    "isEqual:", "isKindOfClass:", "isMemberOfClass:", "kind:", "label", "load", "made", "me", "new",
    "performSelector:", "performSelector:withObject:", "point:", "release", "respondsToSelector:", "retain",
    "retainCount", "sides", "sum:", "superclass", "tag", "triple:", "twice:", "version:", "wheels"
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

static Method msearch (const struct objc_method *m, unsigned n, SEL sel)
{
    for (; n != 0; --n, ++m) {
        if (m->sel == sel) {
            return m;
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

static Method method (Class cls, SEL sel)
{
    const struct objc_category *c;
    Method m;

    for (; cls != Nil; cls = cls->super_class) {
        for (c = cls->state->categories; c != 0; c = c->state->next) {
            m = cls->state->cls == cls ? msearch (c->methods, c->method_count, sel) :
                                         msearch (c->class_methods, c->class_method_count, sel);
            if (m != 0) {
                return m;
            }
        }
        if ((m = msearch (cls->methods, cls->method_count, sel)) != 0) {
            return m;
        }
    }
    return 0;
}

static IMP find (Class cls, SEL sel)
{
    Method m = method (cls, sel);

    return m != 0 ? m->imp : 0;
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

static void forward (id self, SEL sel)
/* A method self lacks: its doesNotRecognizeSelector:, if its class has one; then say so and abort */
{
    IMP imp = find (self->isa, SEL_doesNotRecognizeSelector_C);

    if (imp != 0) {
        ((void (*) (id, SEL, SEL)) imp) (self, SEL_doesNotRecognizeSelector_C, sel);
    }
    fprintf (stderr, "objc: %s doesn't respond to %s\n", self->isa->name, sel_getName (sel));
    abort ();
}

static IMP lookup (Class cls, SEL sel)
/* The method, or 0 (the caller forwards) */
{
    initialize (cls->state->cls);
    return find (cls, sel);
}

int _objc_msgSend (id self, SEL sel, int x)
{
    IMP imp;

    if (self == nil) {
        return 0;
    }
    if ((imp = lookup (self->isa, sel)) == 0) {
        forward (self, sel);
    }
    return ((int (*) (id, SEL, int)) imp) (self, sel, x);
}

struct pt send_point (id self, SEL sel, int k)
{
    IMP imp = lookup (self->isa, sel);

    if (imp == 0) {
        forward (self, sel);
    }
    return ((struct pt (*) (id, SEL, int)) imp) (self, sel, k);
}

int send_sum (id self, SEL sel, int n, ...)
{
    va_list ap;
    int a[4] = { 0, 0, 0, 0 };
    int i;
    IMP imp = lookup (self->isa, sel);

    if (imp == 0) {
        forward (self, sel);
    }
    va_start (ap, n);
    for (i = 0; i < n && i < 4; ++i) {
        a[i] = va_arg (ap, int);
    }
    va_end (ap);
    return ((int (*) (id, SEL, int, ...)) imp) (self, sel, n, a[0], a[1], a[2], a[3]);
}

int super_add (id self, SEL sel, int x)
{
    return ((int (*) (id, SEL, int)) lookup (&Base, sel)) (self, sel, x);
}

int super_count (id self, SEL sel, int x)
{
    return ((int (*) (id, SEL, int)) lookup (&BaseMeta, sel)) (self, sel, x);
}

struct pt super_point (id self, SEL sel, int k)
{
    return ((struct pt (*) (id, SEL, int)) lookup (&Base, sel)) (self, sel, k);
}

void _objc_flush (void)
{
}

/* Selectors made at run time (sel_registerName), numbered on from the table's */
static char **made;
static unsigned nmade;

const char *sel_getName (SEL sel)
{
    if (sel != 0 && sel % 8 == 0 && sel / 8 <= SEL_COUNT) {
        return names[sel / 8];
    }
    if (sel % 8 == 0 && sel / 8 > SEL_COUNT && sel / 8 - SEL_COUNT - 1 < nmade) {
        return made[sel / 8 - SEL_COUNT - 1];
    }
    return 0;
}

SEL sel_registerName (const char *name)
{
    unsigned i;

    for (i = 1; i <= SEL_COUNT; ++i) {
        if (strcmp (names[i], name) == 0) {
            return (SEL) (i * 8);
        }
    }
    for (i = 0; i < nmade; ++i) {
        if (strcmp (made[i], name) == 0) {
            return (SEL) ((SEL_COUNT + 1 + i) * 8);
        }
    }
    made = realloc (made, (nmade + 1) * sizeof made[0]);
    made[nmade] = strcpy (malloc (strlen (name) + 1), name);
    return (SEL) ((SEL_COUNT + 1 + nmade++) * 8);
}

SEL sel_getUid (const char *name)
{
    return sel_registerName (name);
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

id class_createInstance (Class cls, unsigned extra)
{
    id obj;

    /* instance_size counts the target's 4-byte isa: the host's is a pointer */
    if (cls == Nil || (obj = calloc (1, cls->instance_size - 4 + sizeof (struct objc_object) + extra)) == 0) {
        return nil;
    }
    obj->isa = cls;
    return obj;
}

id object_dispose (id obj)
{
    free (obj);
    return nil;
}

Class object_getClass (id obj)
{
    return obj != nil ? obj->isa : Nil;
}

Class class_getSuperclass (Class cls)
{
    return cls != Nil ? cls->super_class : Nil;
}

const char *class_getName (Class cls)
{
    return cls != Nil ? cls->name : "nil";
}

Method class_getInstanceMethod (Class cls, SEL sel)
{
    return method (cls, sel);
}

BOOL class_respondsToSelector (Class cls, SEL sel)
{
    return method (cls, sel) != 0;
}

static void forwarder (id self, SEL sel)
{
    forward (self, sel);
}

IMP class_getMethodImplementation (Class cls, SEL sel)
{
    IMP imp;

    if (cls == Nil) {
        return 0;
    }
    imp = find (cls, sel);
    return imp != 0 ? imp : (IMP) forwarder;
}

static int sameproto (Proto a, Proto b)
{
    return a == b || strcmp (a->name, b->name) == 0;
}

BOOL protocol_conformsToProtocol (Proto proto, Proto other)
{
    unsigned i;

    if (proto == 0 || other == 0) {
        return NO;
    }
    if (sameproto (proto, other)) {
        return YES;
    }
    for (i = 0; i < proto->protocol_count; ++i) {
        if (protocol_conformsToProtocol (proto->protocols[i], other)) {
            return YES;
        }
    }
    return NO;
}

static BOOL inlist (const Proto *l, unsigned n, Proto want)
{
    for (; n != 0; --n, ++l) {
        if (protocol_conformsToProtocol (*l, want)) {
            return YES;
        }
    }
    return NO;
}

BOOL class_conformsToProtocol (Class cls, Proto protocol)
{
    const struct objc_category *c;

    if (cls == Nil || protocol == 0) {
        return NO;
    }
    if (inlist (cls->protocols, cls->protocol_count, protocol)) {
        return YES;
    }
    if (cls->state->cls == cls) {
        for (c = cls->state->categories; c != 0; c = c->state->next) {
            if (inlist (c->protocols, c->protocol_count, protocol)) {
                return YES;
            }
        }
    }
    return NO;
}

const char *protocol_getName (Proto proto)
{
    return proto->name;
}

static long nilmethod (void)
{
    return 0;
}

IMP objc_msg_lookup (id self, SEL sel)
{
    IMP imp;

    if (self == nil) {
        return (IMP) nilmethod;
    }
    imp = lookup (self->isa, sel);
    return imp != 0 ? imp : (IMP) forwarder;
}

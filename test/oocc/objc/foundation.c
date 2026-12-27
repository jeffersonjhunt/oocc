/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#188: libsrc/objc/NSObject.m's and NSAutoreleasePool.m's twin for the host's build: their methods as C
** functions by the names the front end gives them (spec/abi-65816.md section 14), and their records as C data, the
** root's metaclass's superclass the root, which host.c's tables list. A send in them is a call through
** objc_msg_lookup, a super send a call of the superclass's function. heap_free counts what they hold from the heap:
** each object +alloc made and dealloc hasn't freed, and each pool's block. */

#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include "objctest.h"
#include "ns.h"

static long held;

long heap_free (void)
{
    return -held;
}

/* NSObject's instance, and NSAutoreleasePool's, as the front end lays them out */
struct nsobject_layout {
    Class isa;
    unsigned retainCount;
};
struct block {
    struct block *next;
    unsigned count;
    id objects[30];
};
struct pool_layout {
    struct nsobject_layout object;
    struct pool_layout *outer;
    struct block *blocks;
};

#define OBJ(self)       ((struct nsobject_layout *) (self))

static BOOL adopts (Class cls, Proto p)
{
    for (; cls != Nil; cls = class_getSuperclass (cls)) {
        if (class_conformsToProtocol (cls, p)) {
            return YES;
        }
    }
    return NO;
}

/* NSObject's class methods */
void _c_NSObject_initialize (Class self, SEL _cmd) { (void) self; (void) _cmd; }
id _c_NSObject_alloc (Class self, SEL _cmd)
{
    id o = class_createInstance (self, 0);

    (void) _cmd;
    held += o != nil;
    return o;
}
id _c_NSObject_new (Class self, SEL _cmd)
{
    id o = SEND (id, self, alloc);

    (void) _cmd;
    return SEND (id, o, init);
}
Class _c_NSObject_class (Class self, SEL _cmd) { (void) _cmd; return self; }
Class _c_NSObject_superclass (Class self, SEL _cmd) { (void) _cmd; return class_getSuperclass (self); }
BOOL _c_NSObject_conformsToProtocol_C (Class self, SEL _cmd, Proto p) { (void) _cmd; return adopts (self, p); }
id _c_NSObject_retain (Class self, SEL _cmd) { (void) _cmd; return (id) self; }
void _c_NSObject_release (Class self, SEL _cmd) { (void) self; (void) _cmd; }
id _c_NSObject_autorelease (Class self, SEL _cmd) { (void) _cmd; return (id) self; }
unsigned _c_NSObject_retainCount (Class self, SEL _cmd) { (void) self; (void) _cmd; return UINT_MAX; }

/* NSObject's instance methods */
id _i_NSObject_init (id self, SEL _cmd) { (void) _cmd; return self; }
void _i_NSObject_dealloc (id self, SEL _cmd)
{
    (void) _cmd;
    --held;
    object_dispose (self);
}
id _i_NSObject_retain (id self, SEL _cmd)
{
    (void) _cmd;
    ++OBJ (self)->retainCount;
    return self;
}
void _i_NSObject_release (id self, SEL _cmd)
{
    (void) _cmd;
    if (OBJ (self)->retainCount == 0) {
        SEND (void, self, dealloc);
    } else {
        --OBJ (self)->retainCount;
    }
}
id _i_NSObject_autorelease (id self, SEL _cmd)
{
    extern const struct objc_class NSAutoreleasePool;

    (void) _cmd;
    SEND1 (void, &NSAutoreleasePool, addObject_C, id, self);
    return self;
}
unsigned _i_NSObject_retainCount (id self, SEL _cmd) { (void) _cmd; return OBJ (self)->retainCount + 1; }
Class _i_NSObject_class (id self, SEL _cmd) { (void) _cmd; return object_getClass (self); }
Class _i_NSObject_superclass (id self, SEL _cmd)
{
    (void) _cmd;
    return class_getSuperclass (object_getClass (self));
}
BOOL _i_NSObject_isKindOfClass_C (id self, SEL _cmd, Class k)
{
    Class c;

    (void) _cmd;
    for (c = object_getClass (self); c != Nil; c = class_getSuperclass (c)) {
        if (c == k) {
            return YES;
        }
    }
    return NO;
}
BOOL _i_NSObject_isMemberOfClass_C (id self, SEL _cmd, Class k) { (void) _cmd; return object_getClass (self) == k; }
BOOL _i_NSObject_respondsToSelector_C (id self, SEL _cmd, SEL s)
{
    (void) _cmd;
    return class_respondsToSelector (object_getClass (self), s);
}
BOOL _i_NSObject_conformsToProtocol_C (id self, SEL _cmd, Proto p)
{
    (void) _cmd;
    return adopts (object_getClass (self), p);
}
id _i_NSObject_performSelector_C (id self, SEL _cmd, SEL s)
{
    (void) _cmd;
    return ((id (*) (id, SEL)) objc_msg_lookup (self, s)) (self, s);
}
id _i_NSObject_performSelector_CwithObject_C (id self, SEL _cmd, SEL s, id o)
{
    (void) _cmd;
    return ((id (*) (id, SEL, id)) objc_msg_lookup (self, s)) (self, s, o);
}
BOOL _i_NSObject_isEqual_C (id self, SEL _cmd, id o) { (void) _cmd; return self == o; }
unsigned _i_NSObject_hash (id self, SEL _cmd)
{
    unsigned long a = (unsigned long) self;

    (void) _cmd;
    return (unsigned) a ^ (unsigned) (a >> 16);
}
void _i_NSObject_doesNotRecognizeSelector_C (id self, SEL _cmd, SEL s)
{
    (void) _cmd;
    fprintf (stderr, "objc: %s doesn't respond to %s\n", class_getName (object_getClass (self)), sel_getName (s));
    abort ();
}

/* NSAutoreleasePool's */
static struct pool_layout *inner;

#define POOL(self)      ((struct pool_layout *) (self))

void _c_NSAutoreleasePool_addObject_C (Class self, SEL _cmd, id o)
{
    (void) self;
    (void) _cmd;
    if (inner != 0) {
        SEND1 (void, inner, addObject_C, id, o);
        return;
    }
    fprintf (stderr, "objc: no pool: a %s autoreleased with none is never released\n",
             class_getName (object_getClass (o)));
}
id _i_NSAutoreleasePool_init (id self, SEL _cmd)
{
    (void) _cmd;
    POOL (self)->outer = inner;
    inner = POOL (self);
    return self;
}
void _i_NSAutoreleasePool_addObject_C (id self, SEL _cmd, id o)
{
    struct block *b = POOL (self)->blocks;

    (void) _cmd;
    if (b == 0 || b->count == 30) {
        if ((b = malloc (sizeof (struct block))) == 0) {
            abort ();
        }
        ++held;
        b->next = POOL (self)->blocks;
        b->count = 0;
        POOL (self)->blocks = b;
    }
    b->objects[b->count++] = o;
}
void _i_NSAutoreleasePool_drain (id self, SEL _cmd) { (void) _cmd; SEND (void, self, release); }
void _i_NSAutoreleasePool_release (id self, SEL _cmd)
{
    struct pool_layout *p;
    struct block *b;
    id o;

    (void) _cmd;
    for (p = inner; p != 0 && p != POOL (self); p = p->outer) {
    }
    if (p == 0) {
        return;
    }
    while (inner != POOL (self)) {
        SEND (void, inner, release);
    }
    while ((b = POOL (self)->blocks) != 0) {
        if (b->count == 0) {
            POOL (self)->blocks = b->next;
            free (b);
            --held;
        } else {
            o = b->objects[--b->count];
            SEND (void, o, release);
        }
    }
    inner = POOL (self)->outer;
    SEND (void, self, dealloc);
}
id _i_NSAutoreleasePool_retain (id self, SEL _cmd) { (void) _cmd; return self; }
id _i_NSAutoreleasePool_autorelease (id self, SEL _cmd) { (void) _cmd; return self; }

/* The records */
extern const struct objc_class NSObjectMeta, NSObject, NSAutoreleasePoolMeta, NSAutoreleasePool;
static struct objc_class_state nsobjectstate = { 0, &NSObject, 0 };
static struct objc_class_state poolstate = { 0, &NSAutoreleasePool, 0 };

static const struct objc_method nsobjectcm[] = {
    { SEL_initialize, (IMP) _c_NSObject_initialize }, { SEL_alloc, (IMP) _c_NSObject_alloc },
    { SEL_new, (IMP) _c_NSObject_new }, { SEL_class, (IMP) _c_NSObject_class },
    { SEL_superclass, (IMP) _c_NSObject_superclass },
    { SEL_conformsToProtocol_C, (IMP) _c_NSObject_conformsToProtocol_C }, { SEL_retain, (IMP) _c_NSObject_retain },
    { SEL_release, (IMP) _c_NSObject_release }, { SEL_autorelease, (IMP) _c_NSObject_autorelease },
    { SEL_retainCount, (IMP) _c_NSObject_retainCount }
};
static const struct objc_method nsobjectim[] = {
    { SEL_init, (IMP) _i_NSObject_init }, { SEL_dealloc, (IMP) _i_NSObject_dealloc },
    { SEL_retain, (IMP) _i_NSObject_retain }, { SEL_release, (IMP) _i_NSObject_release },
    { SEL_autorelease, (IMP) _i_NSObject_autorelease }, { SEL_retainCount, (IMP) _i_NSObject_retainCount },
    { SEL_class, (IMP) _i_NSObject_class }, { SEL_superclass, (IMP) _i_NSObject_superclass },
    { SEL_isKindOfClass_C, (IMP) _i_NSObject_isKindOfClass_C },
    { SEL_isMemberOfClass_C, (IMP) _i_NSObject_isMemberOfClass_C },
    { SEL_respondsToSelector_C, (IMP) _i_NSObject_respondsToSelector_C },
    { SEL_conformsToProtocol_C, (IMP) _i_NSObject_conformsToProtocol_C },
    { SEL_performSelector_C, (IMP) _i_NSObject_performSelector_C },
    { SEL_performSelector_CwithObject_C, (IMP) _i_NSObject_performSelector_CwithObject_C },
    { SEL_isEqual_C, (IMP) _i_NSObject_isEqual_C }, { SEL_hash, (IMP) _i_NSObject_hash },
    { SEL_doesNotRecognizeSelector_C, (IMP) _i_NSObject_doesNotRecognizeSelector_C }
};
static const struct objc_method poolcm[] = { { SEL_addObject_C, (IMP) _c_NSAutoreleasePool_addObject_C } };
static const struct objc_method poolim[] = {
    { SEL_init, (IMP) _i_NSAutoreleasePool_init }, { SEL_addObject_C, (IMP) _i_NSAutoreleasePool_addObject_C },
    { SEL_drain, (IMP) _i_NSAutoreleasePool_drain }, { SEL_release, (IMP) _i_NSAutoreleasePool_release },
    { SEL_retain, (IMP) _i_NSAutoreleasePool_retain }, { SEL_autorelease, (IMP) _i_NSAutoreleasePool_autorelease }
};

const struct objc_class NSObjectMeta = {
    &NSObjectMeta, &NSObject, "NSObject", nsobjectcm, 10, 0, &nsobjectstate, 0, 0
};
const struct objc_class NSObject = {
    &NSObjectMeta, Nil, "NSObject", nsobjectim, 17, sizeof (struct nsobject_layout), &nsobjectstate, 0, 0
};
const struct objc_class NSAutoreleasePoolMeta = {
    &NSObjectMeta, &NSObjectMeta, "NSAutoreleasePool", poolcm, 1, 0, &poolstate, 0, 0
};
const struct objc_class NSAutoreleasePool = {
    &NSAutoreleasePoolMeta, &NSObject, "NSAutoreleasePool", poolim, 6, sizeof (struct pool_layout), &poolstate, 0, 0
};

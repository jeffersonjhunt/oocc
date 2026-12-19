/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* bench: the Objective-C message send (oocc#117, doc/design/objc-message-send.md section 5). Two classes, Base and
** Sub (Sub's superclass), their records written as <objc/objc.h> lays them out and their method lists filled in at
** the start (a selector, ld65's number, can't be a static initializer in LARGE). Each loop, a function of its own so
** that the profile gives its cycles, makes LOOPS calls of a method of the same body, by a different way:
**
**   empty    no call: the loop's own cost
**   direct   a C call of the method
**   pointer  a C call through a pointer (__callr0)
**   send     a send, cached: _objc_msgSend declared with the method's prototype, so cc65 writes the call form
**   class    a class method, cached
**   nil      a send to nil
**   clear    a cached send after clearing an entry it doesn't use: miss's control
**   miss     a send after clearing its own entry: the method at Base's first entry
**   missup   the same for Sub's object: the method one class up
**
** It prints a checksum of every result. The same source built by the host's C compiler prints the same (bench.py
** checks it): there (BENCH_HOST) a send is a C function that searches the same lists, with no cache.
*/

#include <stdio.h>

#define LOOPS   1000

#ifdef BENCH_HOST

#define __far
typedef unsigned short SEL;
typedef const struct objc_class *Class;
typedef struct objc_object { Class isa; } *id;
typedef void (*IMP) (void);
#define nil ((id) 0)
#define Nil ((Class) 0)
struct objc_method { SEL sel; IMP imp; };
struct objc_class_state { unsigned flags; Class cls; };
struct objc_class {
    Class isa;
    Class super_class;
    const char *name;
    const struct objc_method *methods;
    unsigned method_count;
    unsigned instance_size;
    struct objc_class_state *state;
};
enum { SEL_add_C = 8, SEL_kind_C = 16, SEL_count_C = 24 };
#define OBJC_SELECTOR(m)        extern int unused_##m
#define OBJC_SEL(m)             ((SEL) SEL_##m)

int _objc_msgSend (id self, SEL sel, int x)
{
    Class c;
    unsigned n;

    if (self == nil) {
        return 0;
    }
    for (c = self->isa; c != Nil; c = c->super_class) {
        for (n = 0; n < c->method_count; ++n) {
            if (c->methods[n].sel == sel) {
                return ((int (*) (id, SEL, int)) c->methods[n].imp) (self, sel, x);
            }
        }
    }
    return -1;
}
static unsigned char _objc_cache[8];
static void clearentry (id obj, SEL sel) { (void) obj; (void) sel; _objc_cache[0] = 0; }
static void clearother (id obj, SEL sel) { (void) obj; (void) sel; _objc_cache[0] = 0; }

#else

#include <objc/objc.h>

int _objc_msgSend (id self, SEL sel, int x);

/* The cache (libsrc/objc/cache.s): 8-byte entries, its mask an absolute symbol's value */
extern unsigned char _objc_cache[];
extern const char _objc_cache_mask[];

static unsigned entry (id obj, SEL sel)
{
    return ((unsigned) (unsigned long) obj->isa ^ sel) & (unsigned) (unsigned long) _objc_cache_mask;
}

static void clearentry (id obj, SEL sel)
/* Empty the entry a send of sel to obj probes: its selector 0 */
{
    unsigned e = entry (obj, sel);

    _objc_cache[e] = 0;
    _objc_cache[e + 1] = 0;
}

static void clearother (id obj, SEL sel)
/* Empty the entry after it instead, which no send here uses */
{
    unsigned e = (entry (obj, sel) + 8) & (unsigned) (unsigned long) _objc_cache_mask;

    _objc_cache[e] = 0;
    _objc_cache[e + 1] = 0;
}

#endif

OBJC_SELECTOR (add_C);
OBJC_SELECTOR (kind_C);
OBJC_SELECTOR (count_C);

int base_add (id self, SEL sel, int x);
int base_kind (id self, SEL sel, int x);
int base_count (id self, SEL sel, int x);
int sub_kind (id self, SEL sel, int x);

extern const struct objc_class Base, BaseMeta, Sub, SubMeta;
static struct objc_method basem[2], basecm[1], subm[1];
static struct objc_class_state basestate = { 0, &Base };
static struct objc_class_state substate = { 0, &Sub };
const struct objc_class BaseMeta = { &BaseMeta, Nil, "Base", basecm, 1, 0, &basestate };
const struct objc_class Base = { &BaseMeta, Nil, "Base", basem, 2, 4, &basestate };
const struct objc_class SubMeta = { &BaseMeta, &BaseMeta, "Sub", 0, 0, 0, &substate };
const struct objc_class Sub = { &SubMeta, &Base, "Sub", subm, 1, 4, &substate };

static struct objc_object baseobj, subobj;
static int (*volatile fp) (id self, SEL sel, int x) = base_add;

int base_add (id self, SEL sel, int x) { (void) self; (void) sel; return x + 1; }
int base_kind (id self, SEL sel, int x) { (void) self; (void) sel; return x + 2; }
int base_count (id self, SEL sel, int x) { (void) self; (void) sel; return x + 3; }
int sub_kind (id self, SEL sel, int x) { (void) self; (void) sel; return x + 4; }

/* A loop of LOOPS of CALL, after PRE each time */
#define LOOP(name, pre, call)                                   \
static unsigned short name (id obj, SEL sel)                    \
{                                                               \
    unsigned short s = 0;                                       \
    int i;                                                      \
                                                                \
    for (i = 0; i < LOOPS; ++i) {                               \
        pre;                                                    \
        s += (unsigned short) (call);                           \
    }                                                           \
    return s;                                                   \
}

LOOP (loop_empty, (void) obj, i + sel)
LOOP (loop_direct, (void) 0, base_add (obj, sel, i))
LOOP (loop_pointer, (void) 0, fp (obj, sel, i))
LOOP (loop_send, (void) 0, _objc_msgSend (obj, sel, i))
LOOP (loop_class, (void) 0, _objc_msgSend (obj, sel, i))
LOOP (loop_nil, (void) 0, _objc_msgSend (obj, sel, i))
LOOP (loop_clear, clearother (obj, sel), _objc_msgSend (obj, sel, i))
LOOP (loop_miss, clearentry (obj, sel), _objc_msgSend (obj, sel, i))
LOOP (loop_missup, clearentry (obj, sel), _objc_msgSend (obj, sel, i))

int main (void)
{
    unsigned long sum = 0;
    id b, s;

    basem[0].sel = OBJC_SEL (add_C);
    basem[0].imp = (IMP) base_add;
    basem[1].sel = OBJC_SEL (kind_C);
    basem[1].imp = (IMP) base_kind;
    basecm[0].sel = OBJC_SEL (count_C);
    basecm[0].imp = (IMP) base_count;
    subm[0].sel = OBJC_SEL (kind_C);
    subm[0].imp = (IMP) sub_kind;
    baseobj.isa = &Base;
    subobj.isa = &Sub;
    b = &baseobj;
    s = &subobj;

    /* Fill the cache: the loops below each time the same send */
    sum += (unsigned) _objc_msgSend (b, OBJC_SEL (add_C), 1);
    sum += (unsigned) _objc_msgSend ((id) &Base, OBJC_SEL (count_C), 1);
    sum += (unsigned) _objc_msgSend (s, OBJC_SEL (add_C), 1);

    sum = sum * 31 + loop_empty (b, OBJC_SEL (add_C));
    sum = sum * 31 + loop_direct (b, OBJC_SEL (add_C));
    sum = sum * 31 + loop_pointer (b, OBJC_SEL (add_C));
    sum = sum * 31 + loop_send (b, OBJC_SEL (add_C));
    sum = sum * 31 + loop_class ((id) &Base, OBJC_SEL (count_C));
    sum = sum * 31 + loop_nil (nil, OBJC_SEL (add_C));
    sum = sum * 31 + loop_clear (b, OBJC_SEL (add_C));
    sum = sum * 31 + loop_miss (b, OBJC_SEL (add_C));
    sum = sum * 31 + loop_missup (s, OBJC_SEL (add_C));
    sum += (unsigned) _objc_msgSend (s, OBJC_SEL (kind_C), 1);
    printf ("%lu\n", sum & 0xFFFFFFFFUL);
    return 0;
}

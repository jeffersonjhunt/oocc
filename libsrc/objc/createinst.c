/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0, step B (oocc#184): class_createInstance, an object from the heap. */

#include <stdlib.h>
#include <string.h>
#include <objc/objc.h>



id class_createInstance (Class cls, unsigned extra)
/* instance_size + extra bytes, zeroed, isa cls; nil for Nil, too large, or a full heap */
{
    size_t n;
    id obj;
    void *p;

    if (cls == Nil) {
        return nil;
    }
    n = cls->instance_size + extra;
    if (n < extra || n < sizeof (struct objc_object)) {
        return nil;                             /* past size_t, or too small to hold isa */
    }
    if ((p = malloc (n)) == 0) {
        return nil;
    }
    memset (p, 0, n);
    obj = (id) p;                               /* near to far: MEDIUM's heap is in bank 0 */
    obj->isa = cls;
    return obj;
}

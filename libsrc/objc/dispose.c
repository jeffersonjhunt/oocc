/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0, step B (oocc#184): object_dispose, an object back to the heap. */

#include <stdlib.h>
#include <objc/objc.h>



id object_dispose (id obj)
/* Free obj (class_createInstance's); nil does nothing. Returns nil. */
{
    if (obj != nil) {
#ifdef __OOCC_LARGE__
        free (obj);
#else
        free ((void *) (unsigned) (unsigned long) obj);     /* MEDIUM's heap is in bank 0: its low word */
#endif
    }
    return nil;
}

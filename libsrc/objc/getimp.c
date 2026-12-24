/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0, step B (oocc#184): class_getMethodImplementation. */

#include <objc/objc.h>

void _objc_forward (id self, SEL sel);



IMP class_getMethodImplementation (Class cls, SEL sel)
/* The method for sel an object of cls runs: the runtime's _objc_forward if it
** has none (lookup.c: doesNotRecognizeSelector:, then a stop); 0 for Nil
*/
{
    Method m;

    if (cls == Nil) {
        return 0;
    }
    m = class_getInstanceMethod (cls, sel);
    return m != 0 ? m->imp : (IMP) _objc_forward;
}

/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0, step B (oocc#184): class_respondsToSelector. */

#include <objc/objc.h>



BOOL class_respondsToSelector (Class cls, SEL sel)
/* YES if an object of cls has a method for sel */
{
    return class_getInstanceMethod (cls, sel) != 0 ? YES : NO;
}

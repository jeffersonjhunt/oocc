/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#185: a header #imported twice, and #included after its #import, is read once, in Objective-C (this file) and
** in C (this file copied to import_once.c): it must compile. import_once.h has no include guard, so #import acting as
** #include would define its struct and its object twice, each an error. R239-3: import_once2.h, #included and then
** #imported, is read once too; R239-1: so is import_once3.h, #imported by two spellings of its path. */

#import "import_once.h"
#import "import_once.h"
#include "import_once.h"

#include "import_once2.h"
#import "import_once2.h"

#import "import_once3.h"
#import <import_once3.h>

struct once o = { 3 };

int main (void)
{
    return o.n - 3 + once_count - 1 + once2_count - 2 + once3_count - 3;
}

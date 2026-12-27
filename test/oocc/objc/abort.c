/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0, step B (oocc#184): a method an object lacks, whose class has no doesNotRecognizeSelector:. The runtime
** says so on stderr, "objc: Base doesn't respond to twice:", and calls abort(), which ends the program with
** EXIT_FAILURE (SIGABRT's default). A program of its own, linked with main.c (built with OBJC_ABORT, for its methods
** but not its main()), sub.c, api.c and the records, and run in run816 only (test/oocc/run.sh checks its exit code and
** that line); it must not get past the send, a message expression (oocc#117: built as Objective-C, --objc). */

#include "objctest.h"
#import "classes.h"

int main (void)
{
    id obj = class_createInstance (BaseClass, 0);

    [obj twice: 1];
    return 0;                   /* not reached */
}

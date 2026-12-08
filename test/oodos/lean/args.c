/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: the lean start (plans/lean-start.md). main(argc, argv) under OODOS:
** the compiler's import of initmainargs links the argv start-up (mainargs.s
** and args.c, which test/oodos/run.sh finds in its map), and it prints each
** word as crt0's rules split the command line. Its exit status is argc.
*/

#include <stdio.h>

int main (int argc, char** argv)
{
    int i;

    printf ("argc %d\n", argc);
    for (i = 0; i < argc; ++i) {
        printf ("argv[%d] [%s]\n", i, argv[i]);
    }
    printf ("argv[argc] %s\n", argv[argc] == 0 ? "null" : "not null");
    return argc;
}

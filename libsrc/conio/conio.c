/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: conio stubs for the native 65816 library under run816, which has no
** screen and no keyboard: the programs in test/corpus/val that clear the screen or
** wait for a key (plans/c1e-libc.md, question 3) run on.
*/

#include <conio.h>



void clrscr (void)
{
}



char cgetc (void)
{
    /* No keyboard: as if a key with code 0 were pressed */
    return 0;
}

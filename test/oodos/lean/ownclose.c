/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc issue 174: a program with its own close(), as One Off Doom's port
** had, that calls the library's remove(): it must link, and its own close()
** be the one called. remove() calls unlink(), which was in one module with
** close() (DOOM's D10: the link failed on two closes). run.sh checks that
** the map holds no library close.
*/

#include <stdio.h>
#include <unistd.h>

#ifndef __OODOS__
#define __fastcall__
#endif

static int Closed = -1;

int __fastcall__ close (int fd)
{
    Closed = fd;
    return 0;
}

int main (void)
{
    int r = remove ("NOPE.TXT");

    close (7);
    printf ("remove NOPE.TXT: %d; the program's own close, of %d\n", r, Closed);
    return 0;
}

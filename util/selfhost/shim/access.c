/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc on the OO-2, a study (plans/oocc-on-oo2.md): access(), which OOCLib
** lacks and common/searchpath.c calls, as an fopen for reading. The mode
** isn't checked.
*/

#include <stdio.h>



int access (const char* Name, int Mode)
/* 0 if Name can be opened for reading, else -1 */
{
    FILE* F = fopen (Name, "rb");

    (void) Mode;
    if (F == 0) {
        return -1;
    }
    fclose (F);
    return 0;
}

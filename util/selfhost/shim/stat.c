/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc on the OO-2, a study (plans/oocc-on-oo2.md): stat(), which OOCLib
** lacks, for the size ca65 asks of a file, by fopen, fseek and ftell. The
** time is 0, so an object's file entries carry no time.
*/

#include <stdio.h>
#include <sys/stat.h>



int stat (const char* Path, struct stat* Buf)
/* The file's size in Buf, and 0; or -1 if it can't be opened */
{
    FILE* F = fopen (Path, "rb");

    if (F == 0) {
        return -1;
    }
    fseek (F, 0L, SEEK_END);
    Buf->st_size = ftell (F);
    Buf->st_mtime = 0;
    fclose (F);
    return 0;
}

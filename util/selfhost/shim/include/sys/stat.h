/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc on the OO-2, a study (plans/oocc-on-oo2.md): the part of <sys/stat.h>
** the tools use, a file's size and time, which OOCLib lacks.
*/

#ifndef _SELFHOST_SYS_STAT_H
#define _SELFHOST_SYS_STAT_H

struct stat {
    long          st_size;
    unsigned long st_mtime;
};

int stat (const char* Path, struct stat* Buf);
/* A file's size and time; 0, or -1 */

#endif

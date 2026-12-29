/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc#254: the library's lock points (_OOCLIB_LOCK and _OOCLIB_UNLOCK, the
** heap's and the OO-AP's) call through these two pointers. They point at a
** function that does nothing until the first thrd_create points them at
** mtx_lock and mtx_unlock, so only thrd_create links the locks' code (mtx.o
** and what it uses): a program that starts no thread links none of it.
*/

#include <threads.h>

static int Nothing (mtx_t* mtx)
{
    (void) mtx;
    return thrd_success;
}

int (*__thrd_lock) (mtx_t* mtx) = Nothing;
int (*__thrd_unlock) (mtx_t* mtx) = Nothing;

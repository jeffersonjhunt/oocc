/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc#254: mtx_init and mtx_destroy, apart from mtx.c, as OOCLib's streams
** call them (fopen, freopen, fclose): a program that starts no thread links
** them, and not the locks' code (thhook.c).
*/

#include <threads.h>

int mtx_init (mtx_t* mtx, int type)
{
    if ((type & ~(mtx_recursive | mtx_timed)) != 0) {
        return thrd_error;
    }
    mtx->state = 0;
    mtx->spare = 0;
    mtx->owner = 0;
    mtx->depth = 0;
    mtx->type = (unsigned) type;
    return thrd_success;
}

void mtx_destroy (mtx_t* mtx)
{
    (void) mtx;                 /* OODOS keeps nothing for a lock */
}

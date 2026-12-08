/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: the heap's first arena when the data bank has less than 16 pages free
** (plans/lean-start.md, the owner's answer 1 on the build). Under OODOS the
** program first takes, by MEM_ALLOC in its data segment's bank (MAF_INBANK),
** 16-page blocks until no more fit, then single pages until none is left,
** and gives the last page back: the bank then has one page free and no run
** of 16. malloc(10) must then make its first arena of that page, in the data
** bank, and malloc(300), which a page doesn't hold, one of 16 pages in
** another bank. Built by the host's gcc it prints the same lines
** (test/oodos/run.sh compares them).
*/

#include <stdio.h>
#include <stdlib.h>

#ifdef __OODOS__
#include <oodos.h>

static int in_data;

static unsigned long bank (const void* p)
{
    return (unsigned long) p >> 16;
}

/* MEM_ALLOC of pages in the data bank: its address, or 0 */
static unsigned long take (unsigned pages)
{
    struct oodos_mem_alloc b;

    b.len = sizeof (b);
    b.flags = MAF_INBANK;
    b.pages = pages;
    b.bank = (unsigned) bank (&in_data);
    if (oodos_callp (MEM_ALLOC, &b) != 0) {
        return 0;
    }
    return ((unsigned long) oodos_x << 16) | oodos_a;
}
#endif

int main (void)
{
#ifdef __OODOS__
    unsigned long last = 0;
    unsigned long p;
    char* small;
    char* big;

    while (take (16) != 0) {
    }
    while ((p = take (1)) != 0) {
        last = p;
    }
    if (last == 0) {
        printf ("the data bank: no page was free after the 16-page blocks\n");
        return 1;
    }
    oodos_callp (MEM_FREE, (void*) last);
    small = malloc (10);
    big = malloc (300);
    printf ("the data bank: one page free, no run of 16\n");
    printf ("malloc(10) in the data bank: %s\n", small != 0 && bank (small) == bank (&in_data) ? "yes" : "no");
    printf ("malloc(300) in another bank: %s\n", big != 0 && bank (big) != bank (&in_data) ? "yes" : "no");
#else
    printf ("the data bank: one page free, no run of 16\n");
    printf ("malloc(10) in the data bank: yes\n");
    printf ("malloc(300) in another bank: yes\n");
#endif
    return 0;
}

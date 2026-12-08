/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C4(b), review F2: a volatile read through a pointer whose value is unused must stay, -O or not. run.sh also
** compiles this with -O and counts the loads through [r0],y or [r0] in reads(): one for the char, one for the int,
** two for the long, one for the indexed int; five in all, and no other code here reads through a pointer.
** Seen to fail (plans/c4-large-data.md): OptUnusedWrites taking lda [r0],y for a pseudo-register load. expect: 42 */

volatile int *dev;
volatile char *cdev;
volatile long *ldev;
int g;

void reads(void)
{
    *cdev;
    *dev;
    *ldev;
    dev[3];
    g = 1;
}

int main(void)
{
    static int cell[4];
    static long lcell;
    static char ccell;
    dev = cell;
    cdev = &ccell;
    ldev = &lcell;
    reads();
    return g == 1 ? 42 : 1;
}

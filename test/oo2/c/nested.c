/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C4(c): memcpy() in an interrupt handler while another memcpy is under way (plans/c4-large-data.md, the
** owner's answer 4 (c)). The large model's memcpy moves by MVN through a stub built on the stack per call, so a
** copy in an interrupt handler can't disturb the copy it interrupts; a stub in the data bank would be rewritten by
** the handler's copy, and MVN reads its banks again for each byte, so the interrupted copy would finish in the
** handler's banks. nested.s hooks COM1's receive interrupt; nested.keys types a key 100 ms into the run (oo2run),
** which lands in one of main's copies: they are nearly all of its time, and the setup before the hook ends before
** the key comes. Each copy fills dst from one of two sources in turn, so a copy cut short leaves the other
** source's bytes behind. The large model copies 24 KB from bank 6 or 8 to bank 7 (its data is in bank 4 and its
** heap in bank 5, oo2-large.cfg) and the handler 16 bytes within bank 9; the small model, whose pointers reach
** bank 0 only, copies 6 KB there (its MVN has its banks fixed, so it was never at risk). lib.sh also links this,
** in the large model, with a memcpy whose stub is in the data bank (test/oocc/measure/farmove_a.s), and it must
** fail. */
#include <stdio.h>
#include <string.h>

void nest_hook (void);

volatile unsigned nest_count;

#ifdef __OOCC_LARGE__
#define N       24576u
#define SRC_A   ((unsigned char *) 0x060000L)
#define DST     ((unsigned char *) 0x070000L)
static unsigned char* const SrcB = (unsigned char *) 0x080000L;
#define IN_SRC  ((unsigned char *) 0x090000L)
#define IN_DST  ((unsigned char *) 0x090100L)
#else
#define N       6144u
static unsigned char A[N], B[N], D[N], In[32];
#define SRC_A   A
#define DST     D
static unsigned char* const SrcB = B;
#define IN_SRC  In
#define IN_DST  (In + 16)
#endif

/* nested.s calls it in interrupt context, with its own direct page */
void nest_inner (void)
{
    memcpy (IN_DST, IN_SRC, 16);
    ++nest_count;
}

int main (void)
{
    unsigned i;
    unsigned n;
    const unsigned char* Src = SRC_A;

    memset (SRC_A, 0x11, N);
    memset (SrcB, 0x22, N);
    memset (IN_SRC, 0x33, 16);
    nest_hook ();
    for (n = 0; n < 40 && nest_count == 0; ++n) {
        Src = (n & 1)? SrcB : SRC_A;
        memcpy (DST, Src, N);
    }
    if (nest_count == 0) {
        printf ("no interrupt came\n");
        return 1;
    }
    for (i = 0; i < N; ++i) {
        if (DST[i] != Src[i]) {
            printf ("the interrupted copy is wrong from byte %u: %02X, not %02X\n", i, DST[i], Src[i]);
            return 2;
        }
    }
    if (IN_DST[0] != 0x33 || IN_DST[15] != 0x33) {
        printf ("the handler's copy is wrong\n");
        return 3;
    }
    printf ("a copy interrupted by a copy: right\n");
    return 0;
}

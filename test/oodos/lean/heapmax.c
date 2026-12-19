/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: _heapmaxavail under OODOS is the largest Size malloc can deliver now
** (plans/heapmaxavail.md, the owner's answer): from an arena's free block, a
** new arena or a block of its own. At each check malloc of a byte more must
** fail, then malloc (_heapmaxavail ()) must succeed (from the same state: a
** failed malloc takes nothing), and _heapmaxavail must keep none of the
** blocks it asks OODOS for. A Size it reports for an arena is even (a byte
** more needs a block 2 bytes larger), and one for a block of its own fills
** the longest free run to its last byte, so a byte more fails at the arena
** to own boundary too.
**
** Checked: after a range of allocations and frees, the first leaving one
** 16-page arena whose free block is 4,084 bytes; then with all of OODOS's
** memory taken (MEM_ALLOC, as heapbank.c does), where that block gives 4,080
** (malloc (4082) goes to a block of its own, and there's none); with the
** arenas full too (0); with up to 8 of the data bank's pages given back (a
** new arena steps down to them); with a free run of 16 pages (a block of its
** own of 4,089), and of 15 (malloc puts 3,833 bytes in an arena, not its own
** block). Built by the host's gcc it takes the first part's blocks and prints
** the same line (test/oodos/run.sh compares them).
**
** Under OODOS it first leaves the data bank one free run of DATA_FREE pages
** and holds the rest, so what the arenas and Taking find there doesn't hang
** on how big the program and its library are (the first arena takes 16 of
** them). A bank with no run that long is a setup failure, and says so.
*/

#include <stdio.h>
#include <stdlib.h>

#define HOLD    12
#define STEPS   48

static unsigned Fails;
static unsigned long Seed = 1;

static unsigned Next (unsigned Range)
{
    Seed = Seed * 1103515245UL + 12345UL;
    return (unsigned) ((Seed >> 16) % Range);
}

#ifdef __OODOS__
#include <oodos.h>

#define TAKES   256

static unsigned long Taken[TAKES];      /* OODOS's memory, taken by the program */
static unsigned TakenPages[TAKES];
static unsigned Takes;
static void* Fill[TAKES];
static int InData;

static unsigned Bank (unsigned long P)
{
    return (unsigned) (P >> 16);
}

static void Info (struct oodos_mem_info* I)
{
    I->len = sizeof (*I);
    oodos_callp (MEM_INFO, I);
}

/* MEM_ALLOC of Pages, anywhere (InBank 0) or in InBank - 1: their address, or 0 */
static unsigned long Take (unsigned Pages, unsigned InBank)
{
    struct oodos_mem_alloc B;

    B.len = sizeof (B);
    B.flags = InBank != 0 ? MAF_INBANK : 0;
    B.pages = Pages;
    B.bank = InBank != 0 ? InBank - 1 : 0;
    if (oodos_callp (MEM_ALLOC, &B) != 0) {
        return 0;
    }
    return ((unsigned long) oodos_x << 16) | oodos_a;
}

static void Fail (const char* When, unsigned Max, const char* What)
{
    if (++Fails <= 8) {
        printf ("%s, _heapmaxavail %u: %s\n", When, Max, What);
    }
}

static unsigned Check (const char* When)
{
    struct oodos_mem_info I;
    unsigned Before;
    unsigned Max;
    void* P;

    Info (&I);
    Before = I.blocks;
    Max = _heapmaxavail ();
    Info (&I);
    if (I.blocks != Before) {
        Fail (When, Max, "it kept a block from OODOS");
    }
    P = malloc (Max + 1);
    if (P != 0) {
        Fail (When, Max, "malloc of a byte more succeeded: not the largest");
        free (P);
    }
    if (Max != 0) {
        P = malloc (Max);
        if (P == 0) {
            Fail (When, Max, "malloc of it failed");
        }
        free (P);
    }
    return Max;
}

static void Expect (const char* When, unsigned Want)
{
    unsigned Max = Check (When);

    if (Max != Want) {
        printf ("%s: _heapmaxavail %u, not %u\n", When, Max, Want);
        ++Fails;
    }
}

#define DATA_FREE   20

static unsigned long Held[TAKES];       /* the data bank's pages held from the start */
static unsigned Helds;

/* The data bank left one free run of DATA_FREE pages, the rest held: 0, or a
** setup failure (said)
*/
static int DataBankSetup (void)
{
    unsigned InBank = Bank ((unsigned long) &InData) + 1;
    unsigned Most = 0;
    unsigned Pages;
    unsigned long P;
    unsigned long Run;

    /* Every free run of the bank, longest first */
    for (;;) {
        for (Pages = 256; Pages != 0 && (P = Take (Pages, InBank)) == 0; --Pages) {
        }
        if (Pages == 0 || Helds == TAKES) {
            break;
        }
        if (Helds == 0) {
            Most = Pages;
        }
        Held[Helds++] = P;
    }
    if (Most < DATA_FREE) {
        printf ("heapmax setup: only %u free pages in the data bank, needs %u\n", Most, DATA_FREE);
        ++Fails;
        return 1;
    }
    /* The longest given back, and all but DATA_FREE of it taken again */
    oodos_callp (MEM_FREE, (void*) Held[0]);
    Held[0] = 0;
    if (Most > DATA_FREE) {
        Held[0] = Take (Most - DATA_FREE, InBank);
    }
    Run = Take (DATA_FREE, InBank);
    P = Take (DATA_FREE + 1, InBank);
    if (Run == 0 || P != 0 || (Most > DATA_FREE && Held[0] == 0)) {
        printf ("heapmax setup: the data bank's free run isn't %u pages\n", DATA_FREE);
        ++Fails;
        return 1;
    }
    oodos_callp (MEM_FREE, (void*) Run);
    return 0;
}

/* With OODOS's memory taken: the first arena's block, the arenas full, the
** data bank's pages and runs of 16 and 15 pages given back
*/
static void Taking (void)
{
    struct oodos_mem_info I;
    unsigned long P;
    unsigned Max;
    unsigned Fills = 0;
    unsigned Data = TAKES;
    unsigned Big = TAKES;
    unsigned Pages;
    unsigned k;
    unsigned i;

    for (Info (&I); I.largest1 != 0; Info (&I)) {
        if (Takes == TAKES || (P = Take (I.largest1, 0)) == 0) {
            printf ("OODOS's memory: not taken in %u blocks\n", TAKES);
            ++Fails;
            return;
        }
        Taken[Takes] = P;
        TakenPages[Takes++] = I.largest1;
    }
    Expect ("OODOS's memory taken", 4080);

    while ((Max = _heapmaxavail ()) != 0 && Fills < TAKES && (Fill[Fills] = malloc (Max)) != 0) {
        ++Fills;
    }
    Expect ("the arenas full too", 0);

    /* Up to 8 of the data bank's pages: a new arena steps down to them */
    for (i = 0; i < Takes; ++i) {
        if (Bank (Taken[i]) == Bank ((unsigned long) &InData)) {
            Data = i;
        } else if (Big == TAKES || TakenPages[i] > TakenPages[Big]) {
            Big = i;
        }
    }
    if (Data == TAKES || Big == TAKES || TakenPages[Big] < 17) {
        printf ("OODOS's memory: no block taken in the data bank, or none of 17 pages in another\n");
        ++Fails;
        return;
    }
    Pages = TakenPages[Data];
    oodos_callp (MEM_FREE, (void*) Taken[Data]);
    if (Pages > 8) {
        Take (Pages - 8, Bank (Taken[Data]) + 1);
        Pages = 8;
    }
    for (k = 8; k > Pages; k >>= 1) {
    }
    Expect ("some of the data bank's pages free", k * 256 - 16);

    /* A run of 16 pages, then 15, in another bank */
    oodos_callp (MEM_FREE, (void*) Taken[Big]);
    Take (TakenPages[Big] - 16, Bank (Taken[Big]) + 1);
    Expect ("a free run of 16 pages", 16 * 256 - 7);
    Take (1, Bank (Taken[Big]) + 1);
    Check ("a free run of 15 pages");
}
#else
#define Check(When)
#endif

int main (void)
{
    static void* Held[HOLD];
    unsigned Step;
    unsigned i;
    void* P;

#ifdef __OODOS__
    if (DataBankSetup () != 0) {
        return 1;
    }
#endif
    /* One arena, all free: its one block of 4,084 bytes (a block of 4,000
    ** is too big for an arena of fewer than 16 pages, which the data bank may
    ** step down to)
    */
    P = malloc (4000);
    free (P);
#ifdef __OODOS__
    if (_heapmemavail () != 4084) {
        printf ("the first arena's free bytes: %u, not 4,084\n", _heapmemavail ());
        ++Fails;
    }
#endif
    Check ("the first arena");

    /* Blocks of 1 to 5,000 bytes (some of their own), taken and freed */
    for (Step = 1; Step <= STEPS; ++Step) {
        i = Next (HOLD);
        if (Held[i] != 0) {
            free (Held[i]);
            Held[i] = 0;
        } else {
            Held[i] = malloc (Next (5000) + 1);
            if (Held[i] == 0) {
                printf ("step %u: no block\n", Step);
                ++Fails;
            }
        }
        Check ("a step");
    }
    for (i = 0; i < HOLD; ++i) {
        free (Held[i]);
    }
    Check ("all freed");
#ifdef __OODOS__
    Taking ();
#endif

    printf ("malloc (_heapmaxavail ()) after %u steps of malloc and free, and with OODOS's memory taken: %s\n",
            STEPS, Fails == 0 ? "delivered, and the largest" : "FAILED");
    return Fails != 0;
}

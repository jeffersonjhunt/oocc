/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc C6(a): malloc() and its family under OODOS 2.x (plans/c6-oodos-programs.md,
** part 4), in oodos.lib in place of stdlib/heap.c, whose heap is a bank crt0
** sets aside. Here the memory is OODOS's, by MEM_ALLOC and MEM_FREE (the OODOS
** 2.x Programmer's Guide, chapter 3), as oodos's hw/future/oocc-programs.md
** plans it:
**
**   arenas of 16 pages (4 KB), each within one bank (no MAF_CROSS), taken in
**   the data segment's bank first (MAF_INBANK) and in any bank after, as many
**   as are needed. In the data bank an arena steps down through 8, 4, 2 and 1
**   pages when 16 aren't free there, as long as it still holds the block
**   asked for (plans/lean-start.md, the owner's answer 1 on the build: a
**   small program's data may leave less than 16 pages after it); their blocks
**   as stdlib/heap.c's: a 2-byte size, then the caller's bytes, a free list
**   in address order in each arena, joined to its free neighbours on free().
**   An arena emptied is kept;
**
**   a request too big for an arena, a block of its own from MEM_ALLOC, up
**   to a bank (256 pages), given back to OODOS by free(): a 6-byte header
**   before the caller's bytes says its pages, how far in from the block's
**   start they are, and 1, which no arena block's size is (they are even).
**
** No block includes a bank's last byte (spec/abi-65816.md 9.3): an arena
** that ends at a bank's end leaves its last 2 bytes out, and a block of its
** own is taken a byte longer than it needs, so malloc(65529) is a whole bank
** and malloc(65530) fails. A pointer's bank and address are compared through
** unsigned long, since a pointer walked past a bank's end wraps within it
** (9.5).
*/

#include <errno.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <oodos.h>



typedef struct Block Block;
struct Block {
    unsigned    Size;           /* The whole block, header included: even */
    Block*      Next;           /* The next free block (free blocks only) */
};

typedef struct Arena Arena;
struct Arena {
    Arena*      Next;           /* The next arena */
    Block*      Free;           /* Its free list, in address order */
    char*       End;            /* Its end: the byte after its last block's */
};

#define ARENA_PAGES     16u
#define ARENA_BYTES     (ARENA_PAGES * 256u)
#define HDR             2u      /* The header kept in an arena's block in use */
#define MIN_BLOCK       6u      /* Room for a free block's next pointer, 4 bytes */
#define OWN_HDR         6u      /* A block of its own's header: pages, distance, 1 */
#define OWN_MARK        1u
/* The largest arena block malloc() takes: a whole arena's, less 2 bytes for
** one at a bank's end
*/
#define ARENA_MAX       (ARENA_BYTES - sizeof (Arena) - 2u)     /* ArenaRoom (ARENA_PAGES) */

static Arena*   Arenas;         /* The arenas, oldest first */



static unsigned long Addr (const void* P)
{
    return (unsigned long) P;
}



static unsigned BlockSize (size_t Size)
/* The arena block that holds Size bytes; 0 if no arena block can */
{
    if (Size > ARENA_BYTES) {
        return 0;
    }
    Size = (Size + HDR + 1) & ~1u;
    return Size < MIN_BLOCK? MIN_BLOCK : Size;
}



static unsigned ArenaNeed (unsigned long Size)
/* The arena block that holds Size bytes; 0 if they are a block of its own's */
{
    unsigned Need;

    if (Size > ARENA_BYTES) {
        return 0;
    }
    Need = BlockSize ((size_t) Size);
    return Need > ARENA_MAX? 0 : Need;
}



static unsigned ArenaRoom (unsigned Pages)
/* The largest block an arena of Pages holds wherever it is, at a bank's end
** too
*/
{
    return Pages * 256u - sizeof (Arena) - 2u;
}



static int ArenaPages (struct oodos_mem_alloc* B, unsigned Need)
/* OODOS's pages for an arena that holds a block of Need bytes: in the data
** bank if it has room, 16 pages or fewer, else 16 pages anywhere. 0 if
** OODOS gave them (at oodos_x:oodos_a, B->pages of them)
*/
{
    B->len = sizeof (*B);
    B->flags = MAF_INBANK;
    B->bank = (unsigned) (Addr (&Arenas) >> 16);
    for (B->pages = ARENA_PAGES; B->pages != 0; B->pages >>= 1) {
        if (ArenaRoom (B->pages) < Need) {
            break;              /* smaller ones hold it no better */
        }
        if (oodos_callp (MEM_ALLOC, B) == 0) {
            return 0;
        }
    }
    B->flags = 0;
    B->bank = 0;
    B->pages = ARENA_PAGES;
    return oodos_callp (MEM_ALLOC, B) != 0;
}



static Arena* NewArena (unsigned Need)
/* An arena from OODOS that holds a block of Need bytes, or 0 */
{
    struct oodos_mem_alloc B;
    Arena*  A;
    Block*  F;
    unsigned Low;
    unsigned Bytes;

    if (ArenaPages (&B, Need) != 0) {
        return 0;
    }
    Bytes = B.pages * 256u;
    A = (Arena*) (((unsigned long) oodos_x << 16) | oodos_a);
    Low = oodos_a;
    F = (Block*) (A + 1);
    /* An arena at a bank's end leaves its last bytes out (9.3) */
    F->Size = Bytes - sizeof (Arena) - ((unsigned long) Low + Bytes == 0x10000UL? 2u : 0u);
    F->Next = 0;
    A->Free = F;
    A->End = (char*) F + F->Size;
    A->Next = 0;
    /* At the list's end: the first arenas, the data bank's, are tried first */
    if (Arenas == 0) {
        Arenas = A;
    } else {
        Arena* L = Arenas;
        while (L->Next != 0) {
            L = L->Next;
        }
        L->Next = A;
    }
    return A;
}



static Arena* ArenaOf (const void* P)
/* The arena P is in, or 0 */
{
    Arena* A;
    for (A = Arenas; A != 0; A = A->Next) {
        if (Addr (P) - Addr (A) < Addr (A->End) - Addr (A)) {
            return A;
        }
    }
    return 0;
}



static void* Own (size_t Size, size_t Align)
/* A block of its own, of Size bytes at a multiple of Align (a power of two),
** from OODOS; 0 if it can't be had
*/
{
    struct oodos_mem_alloc B;
    unsigned long Total;
    unsigned long Base;
    unsigned long P;
    unsigned* H;

    /* The header, the alignment's slack, the bytes, and one more, so that
    ** the bytes never reach the block's last, which may be a bank's (9.3)
    */
    Total = (unsigned long) OWN_HDR + (Align > 1? Align - 1 : 0) + Size + 1;
    if (Total > 0x10000UL) {
        errno = ENOMEM;
        return 0;
    }
    B.len = sizeof (B);
    B.flags = 0;
    B.pages = (unsigned) ((Total + 255) >> 8);
    B.bank = 0;
    if (oodos_callp (MEM_ALLOC, &B) != 0) {
        errno = ENOMEM;
        return 0;
    }
    Base = ((unsigned long) oodos_x << 16) | oodos_a;
    P = Base + OWN_HDR;
    if (Align > 1) {
        P = (P + Align - 1) & ~(unsigned long) (Align - 1);
    }
    H = (unsigned*) P;
    H[-3] = B.pages;
    H[-2] = (unsigned) (P - Base);
    H[-1] = OWN_MARK;
    return (void*) P;
}



static int IsOwn (const void* Ptr)
{
    return ((const unsigned*) Ptr)[-1] == OWN_MARK;
}

static size_t OwnRoom (const void* Ptr)
/* The bytes a block of its own has for its caller */
{
    const unsigned* H = Ptr;
    return (size_t) ((unsigned long) H[-3] * 256 - H[-2] - 1);
}



static void* Carve (Arena* A, unsigned Need)
/* First fit for Need bytes in A, or 0 */
{
    Block** Link;
    Block*  B;

    for (Link = &A->Free; (B = *Link) != 0; Link = &B->Next) {
        if (B->Size >= Need) {
            if (B->Size - Need >= MIN_BLOCK) {
                /* Split: the end of the block stays free */
                Block* Rest = (Block*) ((char*) B + Need);
                Rest->Size = B->Size - Need;
                Rest->Next = B->Next;
                *Link = Rest;
                B->Size = Need;
            } else {
                *Link = B->Next;
            }
            return (char*) B + HDR;
        }
    }
    return 0;
}



void* malloc (size_t Size)
{
    unsigned Need = ArenaNeed (Size);
    Arena*   A;
    void*    P;

    if (Size == 0) {
        return 0;
    }
    if (Need == 0) {
        return Own (Size, 1);
    }
    for (A = Arenas; A != 0; A = A->Next) {
        if ((P = Carve (A, Need)) != 0) {
            return P;
        }
    }
    if ((A = NewArena (Need)) == 0) {
        errno = ENOMEM;
        return 0;
    }
    return Carve (A, Need);
}



static void Release (Arena* A, Block* B)
/* B back to A's free list, joined to its free neighbours */
{
    Block*  Prev = 0;
    Block*  Next;

    for (Next = A->Free; Next != 0 && Addr (Next) < Addr (B); Next = Next->Next) {
        Prev = Next;
    }
    if (Next != 0 && Addr (B) + B->Size == Addr (Next)) {
        B->Size += Next->Size;
        Next = Next->Next;
    }
    B->Next = Next;
    if (Prev == 0) {
        A->Free = B;
    } else if (Addr (Prev) + Prev->Size == Addr (B)) {
        Prev->Size += B->Size;
        Prev->Next = B->Next;
    } else {
        Prev->Next = B;
    }
}



void free (void* Ptr)
{
    Arena* A;

    if (Ptr == 0) {
        return;
    }
    if (IsOwn (Ptr)) {
        oodos_callp (MEM_FREE, (char*) Ptr - ((unsigned*) Ptr)[-2]);
        return;
    }
    if ((A = ArenaOf (Ptr)) != 0) {
        Release (A, (Block*) ((char*) Ptr - HDR));
    }
}



void* calloc (size_t Count, size_t Size)
{
    void*  Ptr;
    size_t Total = Count * Size;

    if (Size != 0 && Total / Size != Count) {
        errno = ENOMEM;
        return 0;
    }
    Ptr = malloc (Total);
    if (Ptr != 0) {
        memset (Ptr, 0, Total);
    }
    return Ptr;
}



static void Trim (Arena* A, Block* B, unsigned Need)
/* Make B Need bytes long, giving back its end if that can be a block */
{
    if (B->Size - Need >= MIN_BLOCK) {
        Block* Rest = (Block*) ((char*) B + Need);
        Rest->Size = B->Size - Need;
        B->Size = Need;
        Release (A, Rest);
    }
}



void* realloc (void* Ptr, size_t Size)
{
    void*    New;
    size_t   Old;
    Arena*   A;
    Block*   B;
    Block**  Link;
    Block*   N;
    unsigned Need;

    if (Ptr == 0) {
        return malloc (Size);
    }
    if (Size == 0) {
        free (Ptr);
        return 0;
    }
    if (IsOwn (Ptr)) {
        Old = OwnRoom (Ptr);
        if (Size <= Old) {
            return Ptr;
        }
    } else {
        A = ArenaOf (Ptr);
        B = (Block*) ((char*) Ptr - HDR);
        Old = B->Size - HDR;
        Need = BlockSize (Size);
        if (Need != 0 && B->Size >= Need) {
            Trim (A, B, Need);
            return Ptr;
        }
        /* Grow in place, into a free block after it */
        if (Need != 0) {
            for (Link = &A->Free; (N = *Link) != 0 && Addr (N) < Addr (B); Link = &N->Next) {
            }
            if (N != 0 && Addr (B) + B->Size == Addr (N) && B->Size + N->Size >= Need) {
                *Link = N->Next;
                B->Size += N->Size;
                Trim (A, B, Need);
                return Ptr;
            }
        }
    }

    /* Move it */
    New = malloc (Size);
    if (New != 0) {
        memcpy (New, Ptr, Old < Size? Old : Size);
        free (Ptr);
    }
    return New;
}



int posix_memalign (void** MemPtr, size_t Align, size_t Size)
/* A block of Size bytes at a multiple of Align, a power of two; EINVAL for a
** bad alignment or a size of 0, as cc65's, and *MemPtr is 0 on any failure.
** In an arena, the block is taken large enough to find an aligned start in
** it with room for a free block before it, which is given back, and then
** trimmed; a larger one is a block of its own, aligned in it.
*/
{
    char*    Raw;
    char*    P;
    Arena*   Ar;
    Block*   B;
    Block*   A;
    unsigned Need;
    unsigned long Room = (unsigned long) Size + Align + HDR + MIN_BLOCK;

    *MemPtr = 0;
    if (Align == 0 || (Align & (Align - 1)) != 0 || Size == 0) {
        return EINVAL;
    }
    /* As malloc judges Room, or it gives a block of its own, not in an arena */
    if (ArenaNeed (Room) == 0) {
        P = Own (Size, Align);
        if (P == 0) {
            return ENOMEM;
        }
        *MemPtr = P;
        return 0;
    }
    Need = BlockSize (Size);
    if ((Raw = malloc ((size_t) Room)) == 0) {
        return ENOMEM;
    }
    Ar = ArenaOf (Raw);

    /* The first aligned P with a gap before it of 0 or room for a block: the
    ** low 16 bits are enough to align by (Align < 64K)
    */
    P = Raw + ((Align - ((unsigned) Addr (Raw) & (Align - 1))) & (Align - 1));
    while (P != Raw && (unsigned) (P - Raw) < MIN_BLOCK) {
        P += Align;
    }
    B = (Block*) (Raw - HDR);
    if (P != Raw) {
        A = (Block*) (P - HDR);
        A->Size = B->Size - (unsigned) (P - Raw);
        B->Size = (unsigned) (P - Raw);
        Release (Ar, B);
        B = A;
    }
    Trim (Ar, B, Need);
    *MemPtr = P;
    return 0;
}



size_t __heapmemavail (void)
/* The bytes free in the arenas, headers included, as cc65's counts its free
** blocks: a total, not a request malloc() can meet (cc65's doc says as much),
** and none of OODOS's memory, which malloc() has yet to ask for
*/
{
    size_t  Sum = 0;
    Arena*  A;
    Block*  B;

    for (A = Arenas; A != 0; A = A->Next) {
        for (B = A->Free; B != 0; B = B->Next) {
            Sum += B->Size;
        }
    }
    return Sum;
}



size_t __heapmaxavail (void)
/* The largest Size malloc() can deliver now (cc65's "the largest block that
** may be allocated from the heap using malloc"; plans/heapmaxavail.md), the
** largest of: one ArenaNeed puts in an arena that fits a free block there;
** one a new arena holds, if OODOS gives one as malloc() would take it (asked
** for, then given back); and one past ArenaNeed's limit, a block of its own,
** that OODOS's longest free run within a bank holds. 0 if there is none.
*/
{
    struct oodos_mem_alloc N;
    struct oodos_mem_info I;
    size_t   Max = 0;
    unsigned Room;
    unsigned long Own;
    Arena*   A;
    Block*   B;

    for (A = Arenas; A != 0; A = A->Next) {
        for (B = A->Free; B != 0; B = B->Next) {
            Room = B->Size;
            if (Room > ARENA_MAX) {
                Room = ARENA_MAX;
            }
            Room &= ~1u;
            if (Room >= MIN_BLOCK && Room - HDR > Max) {
                Max = Room - HDR;
            }
        }
    }
    /* A new arena: the largest malloc() takes, 16 pages anywhere, else the
    ** data bank's largest it steps down to
    */
    if (ArenaPages (&N, ARENA_MAX) == 0 || ArenaPages (&N, MIN_BLOCK) == 0) {
        oodos_callp (MEM_FREE, (void*) (((unsigned long) oodos_x << 16) | oodos_a));
        Room = ArenaRoom (N.pages);
        if (Room - HDR > Max) {
            Max = Room - HDR;
        }
    }
    /* A block of its own: only a Size ArenaNeed sends there */
    I.len = sizeof (I);
    if (oodos_callp (MEM_INFO, &I) == 0 && I.largest1 != 0) {
        Own = (unsigned long) I.largest1 * 256 - OWN_HDR - 1;
        if (ArenaNeed (Own) == 0 && Own > Max) {
            Max = (size_t) Own;
        }
    }
    return Max;
}

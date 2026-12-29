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
**   small program's data may leave less than 16 pages after it). Elsewhere
**   OODOS's runs grow: 16 pages, then 32, 64, 128 and a bank (or as many
**   halved as OODOS has), cut into arenas as they are needed, since OODOS's
**   table of runs (512 for every program and OODOS itself) would be full
**   long before its memory at 4 KB a run. An arena emptied is kept;
**
**   a request too big for an arena, a block of its own from MEM_ALLOC, up
**   to a bank (256 pages), given back to OODOS by free(): a 6-byte header
**   before the caller's bytes says its pages, how far in from the block's
**   start they are, and 1, which no arena block's header is.
**
** An arena's blocks (oocc on the OO-2, plans/oocc-on-oo2.md, question 3: the
** arenas walked one by one cost more than a compiler's own work): a 2-byte
** header, then the caller's bytes. The header holds the block's size (even,
** under 8 KB), whether the block is free, and whether the block before it
** is; a free block also has its size in its last 2 bytes, so free() finds
** both its neighbours from the block alone and joins them, with no walk.
** An arena ends with a header of size 0, never free, which stops the join.
** Free blocks are in lists by size (size classes, 8 bytes wide below 256
** and four to each power of two above), doubly linked, with a bitmap of the
** lists that have any: malloc() looks at the first few blocks of the list
** its size falls in, then takes the first block of the next list up that
** has one, and only when there is none walks its own list to its end before
** asking OODOS for an arena. So every block that fits is still found (as
** _heapmaxavail promises), and the walks the arenas once needed are gone.
**
** The top (oocc issue 80, design B): one free block at an arena's end is
** kept out of the lists, and the heap remembers where it starts and its
** size. Most blocks the tools take are new, and they come from the top by
** moving its start, not by taking a list's block, splitting it and putting
** the rest in another list. malloc() takes the top when no list from its
** own class up has a block, as if it were larger than any; a new arena's
** free block is the top, and so is a list's block at an arena's end that
** malloc() takes, the top before either going to its list. A block freed
** next to the top joins it, and realloc() grows a block next to it into
** it. The top's header is kept, as a free block's, but not its foot: the
** end of its arena follows it, which is never freed.
**
** No block includes a bank's last byte (spec/abi-65816.md 9.3): an arena
** that ends at a bank's end leaves its last 2 bytes out, and a block of its
** own is taken a byte longer than it needs, so malloc(65529) is a whole bank
** and malloc(65530) fails. Arenas keep the sizes they always had: a 16-page
** arena's free block is 4,084 bytes (4,082 at a bank's end), the arena's
** 12 bytes of overhead now its 10-byte head (unused) and its end's header.
*/

#include <errno.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <oodos.h>



typedef struct Block Block;
struct Block {
    unsigned    Head;           /* Size | FREE | PREV_FREE */
    Block*      Next;           /* Free blocks only: the next in its list */
    Block*      Prev;           /* ... and the one before, or 0 */
};

#define ARENA_PAGES     16u
#define ARENA_BYTES     (ARENA_PAGES * 256u)
#define ARENA_HEAD      10u     /* The bytes before an arena's first block */
#define END_MARK        2u      /* The header that ends an arena */
#define HDR             2u      /* The header kept in an arena's block in use */
#define FOOT            2u      /* A free block's size, in its last 2 bytes */
#define MIN_BLOCK       ((unsigned) sizeof (Block) + FOOT)
#define SIZE_MASK       0x1FFFu
#define FREE            0x8000u /* The block is free */
#define PREV_FREE       0x4000u /* The block before it is free */
#define OWN_HDR         6u      /* A block of its own's header: pages, distance, 1 */
#define OWN_MARK        1u
/* The largest arena block malloc() takes: a whole arena's, less 2 bytes for
** one at a bank's end
*/
#define ARENA_MAX       (ARENA_BYTES - ARENA_HEAD - END_MARK - 2u)     /* ArenaRoom (ARENA_PAGES) */

#define CLASSES         48u     /* Size classes: Class() */
#define MAP_WORDS       (CLASSES / 16u)

static Block*   Lists[CLASSES]; /* The free blocks, a list a class */
static unsigned Map[MAP_WORDS]; /* A bit a class: its list has a block */
static char*    Reserve;        /* The arenas to come, of the last run taken */
static unsigned ReservePages;   /* Its pages: a multiple of 16 */
static unsigned RunPages = ARENA_PAGES;     /* The next run's pages, anywhere */
static Block*   Top;            /* The top: an arena's free end, in no list, or 0 */
static unsigned TopSize;        /* Its bytes, at least MIN_BLOCK (0 with no top) */

/* The bitmap's steps by table, not by shifts (oocc issue 80, design A): a
** shift by a variable is a loop on the 65816. Bit[n] is bit n of a word, and
** 0 - Bit[n] the bits from n up; Low[n] is the lowest bit set in a nibble n.
*/
static const unsigned Bit[16] = {
    0x0001u, 0x0002u, 0x0004u, 0x0008u, 0x0010u, 0x0020u, 0x0040u, 0x0080u,
    0x0100u, 0x0200u, 0x0400u, 0x0800u, 0x1000u, 0x2000u, 0x4000u, 0x8000u
};
static const unsigned char Low[16] = { 0, 0, 1, 0, 2, 0, 1, 0, 3, 0, 1, 0, 2, 0, 1, 0 };

/* The small helpers as macros, without a call's cost (issue 80): At(P, n),
** the block n bytes after P (within P's bank); SizeOf(B), a block's size;
** CLASS(S), Class(S) with its commonest case, a block under 256 bytes, in
** line (S a plain variable: it is read more than once)
*/
#define At(P, Offset)   ((Block*) ((char*) (P) + (Offset)))
#define SizeOf(B)       ((B)->Head & SIZE_MASK)
#define CLASS(S)        ((S) < 256u? (S) >> 3 : Class (S))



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
    return Pages * 256u - ARENA_HEAD - END_MARK - 2u;
}



static unsigned Class (unsigned Size)
/* The size class of a free block of Size bytes (12 to 4,094) */
{
    if (Size < 256u) {
        return Size >> 3;                               /* 1 to 31 */
    } else if (Size < 512u) {
        return 32u + ((Size - 256u) >> 6);              /* 32 to 35 */
    } else if (Size < 1024u) {
        return 36u + ((Size - 512u) >> 7);              /* 36 to 39 */
    } else if (Size < 2048u) {
        return 40u + ((Size - 1024u) >> 8);             /* 40 to 43 */
    }
    return 44u + ((Size - 2048u) >> 9);                 /* 44 to 47 */
}



static void Insert (Block* B, unsigned Size)
/* B, Size bytes, a free block: its header, its foot, and at its list's head.
** Its neighbour before it is never free (free blocks are always joined).
*/
{
    unsigned C = CLASS (Size);
    Block*   N = Lists[C];

    B->Head = Size | FREE;
    *(unsigned*) ((char*) B + Size - FOOT) = Size;
    B->Prev = 0;
    B->Next = N;
    if (N != 0) {
        N->Prev = B;
    } else {
        Map[C >> 4] |= Bit[C & 15u];    /* a list that had none: its bit */
    }
    Lists[C] = B;
}



static void Unlink (Block* B)
/* A free block B out of its list */
{
    Block*   P = B->Prev;
    Block*   N = B->Next;
    unsigned C;

    if (P != 0) {
        P->Next = N;
    } else {
        /* The list's head: its class only now */
        C = SizeOf (B);
        C = CLASS (C);
        if ((Lists[C] = N) == 0) {
            Map[C >> 4] &= ~Bit[C & 15u];
        }
    }
    if (N != 0) {
        N->Prev = P;
    }
}



static Block* Above (unsigned C)
/* The first block of the first list from class C up that has one, or 0 */
{
    unsigned W = C >> 4;
    unsigned Bits;

    if (C >= CLASSES) {
        return 0;
    }
    Bits = Map[W] & (0u - Bit[C & 15u]);
    while (Bits == 0) {
        if (++W == MAP_WORDS) {
            return 0;
        }
        Bits = Map[W];
    }
    /* Its lowest bit set: by byte, by nibble, then the nibble's by Low */
    C = W << 4;
    if ((Bits & 0xFFu) == 0) {
        Bits >>= 8;
        C += 8;
    }
    if ((Bits & 0x0Fu) == 0) {
        Bits >>= 4;
        C += 4;
    }
    return Lists[C + Low[Bits & 15u]];
}



static Block* Walk (unsigned Need, unsigned C)
/* A free block of at least Need bytes in its class C's list, walked to its
** end, or 0 if there is none
*/
{
    Block*   B;

    for (B = Lists[C]; B != 0; B = B->Next) {
        if (SizeOf (B) >= Need) {
            return B;
        }
    }
    return 0;
}



static void* Take (Block* B, unsigned Need)
/* Need bytes from the free block B: the caller's bytes */
{
    unsigned Size = SizeOf (B);

    Unlink (B);
    if (Size - Need >= MIN_BLOCK) {
        /* Split: the end stays free */
        B->Head = Need;
        Insert (At (B, Need), Size - Need);
    } else {
        B->Head = Size;
        At (B, Size)->Head &= ~PREV_FREE;
    }
    return (char*) B + HDR;
}



static void* TopCut (Block* B, unsigned Size, unsigned Need)
/* B, Size bytes to its arena's end (the top's, or a block in use and the
** top after it), made Need bytes long: the rest is the top, or B's if it
** is too small to be a block. The caller's bytes.
*/
{
    unsigned Rest = Size - Need;
    unsigned Prev = B->Head & PREV_FREE;

    if (Rest >= MIN_BLOCK) {
        B->Head = Need | Prev;
        Top = At (B, Need);
        TopSize = Rest;
        Top->Head = Rest | FREE;
    } else {
        B->Head = Size | Prev;
        At (B, Size)->Head &= ~PREV_FREE;
        Top = 0;
        TopSize = 0;
    }
    return (char*) B + HDR;
}



static void Release (Block* B, unsigned Size)
/* The block B in use, Size bytes, free: joined to its free neighbours. One
** next to the top joins it, and the top moves down to start where it does.
*/
{
    Block*   N = At (B, Size);
    unsigned Prev;
    int      ToTop = 0;

    if (N == Top) {
        ToTop = 1;
        Size += TopSize;
    } else if ((N->Head & FREE) != 0) {
        Unlink (N);
        Prev = SizeOf (N);
        Size += Prev;
        N = At (N, Prev);
    }
    if ((B->Head & PREV_FREE) != 0) {
        Prev = ((unsigned*) B)[-1];
        B = (Block*) ((char*) B - Prev);
        Unlink (B);
        Size += Prev;
    }
    if (ToTop) {
        Top = B;
        TopSize = Size;
        B->Head = Size | FREE;
        return;
    }
    Insert (B, Size);
    N->Head |= PREV_FREE;
}



static int DataBankPages (struct oodos_mem_alloc* B, unsigned Need)
/* OODOS's pages for an arena in the data bank that holds a block of Need
** bytes: 16, or as few as 1, if it has them. 0 if OODOS gave them (at
** oodos_x:oodos_a, B->pages of them)
*/
{
    B->len = sizeof (*B);
    B->flags = MAF_INBANK;
    B->bank = (unsigned) (Addr (Lists) >> 16);
    for (B->pages = ARENA_PAGES; B->pages != 0; B->pages >>= 1) {
        if (ArenaRoom (B->pages) < Need) {
            break;              /* smaller ones hold it no better */
        }
        if (oodos_callp (MEM_ALLOC, B) == 0) {
            return 0;
        }
    }
    return 1;
}



static int ArenaPages (struct oodos_mem_alloc* B, unsigned Need)
/* OODOS's pages for an arena that holds a block of Need bytes, as NewArena
** asks when it has no reserve: in the data bank if it has room, else 16
** pages anywhere (the least a run it asks for there may be). 0 if OODOS
** gave them (at oodos_x:oodos_a, B->pages of them)
*/
{
    if (DataBankPages (B, Need) == 0) {
        return 0;
    }
    B->flags = 0;
    B->bank = 0;
    B->pages = ARENA_PAGES;
    return oodos_callp (MEM_ALLOC, B) != 0;
}



static int NewArena (unsigned Need)
/* An arena that holds a block of Need bytes, its one free block the top
** (the top before it, if any, to its list):
** from the reserve if it has one, else from the data bank (DataBankPages),
** else a run of RunPages anywhere, or as many halved as OODOS can give, whose
** pages past the first arena's are the reserve. 0 if OODOS has none.
*/
{
    struct oodos_mem_alloc B;
    char*    A;
    unsigned Pages = ARENA_PAGES;
    unsigned End;

    if (ReservePages != 0) {
        A = Reserve;
        Reserve += ARENA_BYTES;
        ReservePages -= ARENA_PAGES;
    } else {
        B.len = sizeof (B);
        if (DataBankPages (&B, Need) == 0) {
            Pages = B.pages;
        } else {
            B.flags = 0;
            B.bank = 0;
            for (B.pages = RunPages; oodos_callp (MEM_ALLOC, &B) != 0; B.pages >>= 1) {
                if (B.pages == ARENA_PAGES) {
                    return 0;
                }
            }
            if (RunPages < 256u) {
                RunPages <<= 1;
            }
            if (B.pages > ARENA_PAGES) {
                Reserve = (char*) (((unsigned long) oodos_x << 16) | oodos_a) + ARENA_BYTES;
                ReservePages = B.pages - ARENA_PAGES;
            }
        }
        A = (char*) (((unsigned long) oodos_x << 16) | oodos_a);
    }
    End = Pages * 256u - END_MARK;
    /* An arena at a bank's end leaves its last bytes out (9.3) */
    if ((Addr (A) & 0xFFFFUL) + Pages * 256u == 0x10000UL) {
        End -= 2u;
    }
    At (A, End)->Head = PREV_FREE;
    if (Top != 0) {
        Insert (Top, TopSize);
    }
    Top = At (A, ARENA_HEAD);
    TopSize = End - ARENA_HEAD;
    Top->Head = TopSize | FREE;
    return 1;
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



static void* Malloc (size_t Size)
{
    unsigned Need;
    unsigned C;
    unsigned n;
    Block*   B;

    /* ArenaNeed (Size) in line (issue 80): an arena's block for up to
    ** ARENA_MAX - HDR bytes, else a block of its own
    */
    if (Size == 0) {
        return 0;
    }
    if (Size > ARENA_MAX - HDR) {
        return Own (Size, 1);
    }
    Need = (Size + HDR + 1) & ~1u;
    if (Need < MIN_BLOCK) {
        Need = MIN_BLOCK;
    }
    /* The first few of its own class's list; then the first of the next
    ** list up that has one (every block in a higher class is larger than
    ** Need), which becomes the top if it is an arena's free end; then the
    ** top, cut by moving its start; its own list to its end only when
    ** nothing else would do; and only then a new arena, the top from then
    */
    C = CLASS (Need);
    for (B = Lists[C], n = 0; B != 0 && n < 4; B = B->Next, ++n) {
        if (SizeOf (B) >= Need) {
            return Take (B, Need);
        }
    }
    if ((B = Above (C + 1)) != 0) {
        n = SizeOf (B);
        if (SizeOf (At (B, n)) == 0) {
            /* An arena's free end: the top, the top before it to its list
            ** (as a new arena would be: a heap whose arenas are all free
            ** again then takes them as it took them new)
            */
            Unlink (B);
            if (Top != 0) {
                Insert (Top, TopSize);
            }
            Top = B;
            TopSize = n;
            return TopCut (B, n, Need);
        }
        return Take (B, Need);
    }
    if (Top != 0 && TopSize >= Need) {
        return TopCut (Top, TopSize, Need);
    }
    if ((B = Walk (Need, C)) != 0) {
        return Take (B, Need);
    }
    if (NewArena (Need) == 0) {
        errno = ENOMEM;
        return 0;
    }
    return TopCut (Top, TopSize, Need);
}



static void Free (void* Ptr)
{
    Block* B;

    if (Ptr == 0) {
        return;
    }
    if (IsOwn (Ptr)) {
        oodos_callp (MEM_FREE, (char*) Ptr - ((unsigned*) Ptr)[-2]);
        return;
    }
    B = (Block*) ((char*) Ptr - HDR);
    if ((B->Head & FREE) == 0) {
        Release (B, SizeOf (B));
    }
}



static void* Calloc (size_t Count, size_t Size)
{
    void*  Ptr;
    size_t Total = Count * Size;

    /* Two factors below 256 can't overflow: no divide for them (oocc#91) */
    if ((Count | Size) > 0xFF && Size != 0 && Total / Size != Count) {
        errno = ENOMEM;
        return 0;
    }
    Ptr = Malloc (Total);
    if (Ptr != 0) {
        memset (Ptr, 0, Total);
    }
    return Ptr;
}



static void Trim (Block* B, unsigned Need)
/* Make the block B in use Need bytes long, giving back its end if that can
** be a block
*/
{
    unsigned Size = SizeOf (B);
    Block*   Rest;

    if (Size - Need >= MIN_BLOCK) {
        B->Head = Need | (B->Head & PREV_FREE);
        Rest = At (B, Need);
        Rest->Head = Size - Need;
        Release (Rest, Size - Need);
    }
}



static void* Realloc (void* Ptr, size_t Size)
{
    void*    New;
    size_t   Old;
    Block*   B;
    Block*   N;
    unsigned Need;

    if (Ptr == 0) {
        return Malloc (Size);
    }
    if (Size == 0) {
        Free (Ptr);
        return 0;
    }
    if (IsOwn (Ptr)) {
        Old = OwnRoom (Ptr);
        if (Size <= Old) {
            return Ptr;
        }
    } else {
        B = (Block*) ((char*) Ptr - HDR);
        Old = SizeOf (B) - HDR;
        Need = BlockSize (Size);
        if (Need != 0 && SizeOf (B) >= Need) {
            Trim (B, Need);
            return Ptr;
        }
        /* Grow in place, into the top if it is next (what is left is still
        ** the top), else into a free block after it
        */
        N = At (B, SizeOf (B));
        if (N == Top) {
            if (Need != 0 && (unsigned long) SizeOf (B) + TopSize >= Need) {
                TopCut (B, SizeOf (B) + TopSize, Need);
                return Ptr;
            }
        } else if (Need != 0 && (N->Head & FREE) != 0 && (unsigned long) SizeOf (B) + SizeOf (N) >= Need) {
            Unlink (N);
            B->Head += SizeOf (N);
            At (B, SizeOf (B))->Head &= ~PREV_FREE;
            Trim (B, Need);
            return Ptr;
        }
    }

    /* Move it */
    New = Malloc (Size);
    if (New != 0) {
        memcpy (New, Ptr, Old < Size? Old : Size);
        Free (Ptr);
    }
    return New;
}



static int PosixMemalign (void** MemPtr, size_t Align, size_t Size)
/* A block of Size bytes at a multiple of Align, a power of two; EINVAL for a
** bad alignment or a size of 0, as cc65's, and *MemPtr is 0 on any failure.
** In an arena, the block is taken large enough to find an aligned start in
** it with room for a free block before it, which is given back, and then
** trimmed; a larger one is a block of its own, aligned in it.
*/
{
    char*    Raw;
    char*    P;
    Block*   B;
    Block*   A;
    unsigned Gap;
    unsigned Need;
    unsigned long Room;

    *MemPtr = 0;
    if (Align == 0 || (Align & (Align - 1)) != 0 || Size == 0) {
        return EINVAL;
    }
    /* The block the caller's bytes need, at least MIN_BLOCK, as the aligned
    ** start must still leave them after the gap before it: Room, the bytes
    ** taken, holds it, the alignment and a gap's free block. As malloc judges
    ** Room, or it gives a block of its own, not in an arena.
    */
    Need = BlockSize (Size);
    Room = (unsigned long) Need + Align + MIN_BLOCK;
    if (Need == 0 || ArenaNeed (Room) == 0) {
        P = Own (Size, Align);
        if (P == 0) {
            return ENOMEM;
        }
        *MemPtr = P;
        return 0;
    }
    if ((Raw = Malloc ((size_t) Room)) == 0) {
        return ENOMEM;
    }

    /* The first aligned P with a gap before it of 0 or room for a block: the
    ** low 16 bits are enough to align by (Align < 64K)
    */
    P = Raw + ((Align - ((unsigned) Addr (Raw) & (Align - 1))) & (Align - 1));
    while (P != Raw && (unsigned) (P - Raw) < MIN_BLOCK) {
        P += Align;
    }
    B = (Block*) (Raw - HDR);
    if (P != Raw) {
        Gap = (unsigned) (P - Raw);
        A = (Block*) (P - HDR);
        A->Head = SizeOf (B) - Gap;
        B->Head = Gap | (B->Head & PREV_FREE);
        Release (B, Gap);
        B = A;
    }
    Trim (B, Need);
    *MemPtr = P;
    return 0;
}



static size_t MemAvail (void)
/* The bytes free in the arenas, headers included, the top's too, as cc65's
** counts its free blocks: a total, not a request malloc() can meet (cc65's
** doc says as much), and none of OODOS's memory, which malloc() has yet to
** ask for
*/
{
    size_t   Sum = 0;
    unsigned C;
    Block*   B;

    for (C = 0; C < CLASSES; ++C) {
        for (B = Lists[C]; B != 0; B = B->Next) {
            Sum += SizeOf (B);
        }
    }
    return Sum + TopSize;
}



static size_t MaxAvail (void)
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
    unsigned C;
    Block*   B;

    /* The lists' blocks, and last (C == CLASSES) the top */
    for (C = 0; C <= CLASSES; ++C) {
        for (B = C < CLASSES? Lists[C] : Top; B != 0; B = C < CLASSES? B->Next : 0) {
            Room = SizeOf (B);
            if (Room > ARENA_MAX) {
                Room = ARENA_MAX;
            }
            Room &= ~1u;
            if (Room >= MIN_BLOCK && Room - HDR > Max) {
                Max = Room - HDR;
            }
        }
    }
    /* A new arena: from the reserve, or the largest malloc() takes, 16 pages
    ** anywhere, else the data bank's largest it steps down to
    */
    if (ReservePages != 0) {
        if (ArenaRoom (ARENA_PAGES) - HDR > Max) {
            Max = ArenaRoom (ARENA_PAGES) - HDR;
        }
    } else if (ArenaPages (&N, ARENA_MAX) == 0 || ArenaPages (&N, MIN_BLOCK) == 0) {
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



/* oocc#254: the heap under one lock, __oodos_heap_mtx, taken once a second
** thread has existed (__thrd_live), so threads' blocks never overlap
*/
#include <threads.h>

mtx_t __oodos_heap_mtx;

#define LOCK()          do { if (__thrd_live) mtx_lock (&__oodos_heap_mtx); } while (0)
#define UNLOCK()        do { if (__thrd_live) mtx_unlock (&__oodos_heap_mtx); } while (0)

void* malloc (size_t Size)
{
    void* P;

    LOCK ();
    P = Malloc (Size);
    UNLOCK ();
    return P;
}

void free (void* Ptr)
{
    LOCK ();
    Free (Ptr);
    UNLOCK ();
}

void* calloc (size_t Count, size_t Size)
{
    void* P;

    LOCK ();
    P = Calloc (Count, Size);
    UNLOCK ();
    return P;
}

void* realloc (void* Ptr, size_t Size)
{
    void* P;

    LOCK ();
    P = Realloc (Ptr, Size);
    UNLOCK ();
    return P;
}

int posix_memalign (void** MemPtr, size_t Align, size_t Size)
{
    int R;

    LOCK ();
    R = PosixMemalign (MemPtr, Align, Size);
    UNLOCK ();
    return R;
}

size_t __heapmemavail (void)
{
    size_t N;

    LOCK ();
    N = MemAvail ();
    UNLOCK ();
    return N;
}

size_t __heapmaxavail (void)
{
    size_t N;

    LOCK ();
    N = MaxAvail ();
    UNLOCK ();
    return N;
}

/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: malloc(), calloc(), realloc() and free() for the native 65816 library
** (libsrc/), in place of PDCLib's dlmalloc, which is written for
** 32-bit and 64-bit machines.
**
** The heap lies between the end of BSS and the end of crt0's RAM
** (oocc_heap_lo and oocc_heap_hi, from crt0.s), below the stack. A block is a
** 2-byte size (the whole block's) and then the caller's bytes; a free
** block keeps a pointer to the next free one in its first 2 of them (4 in the
** large data model, oocc C4(c): spec/abi-65816.md section 9). In the large
** model the heap is a bank of its own, from its first byte to its second-last
** (crt0.s): no block crosses a bank or ends at a bank's last byte (9.3). The free
** list is kept in address order, and free() joins a block to its free
** neighbours and gives the top of the heap back.
**
** As cc65's heap does (plans/c1e-libc.md, answer 6), realloc() grows a block
** in place when the space after it is free, and gives back the end of a block
** it shrinks; posix_memalign(), _heapmemavail() and _heapmaxavail() are here
** too.
*/

#include <errno.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>



/* From crt0.s */
extern char* const oocc_heap_lo;
extern char* const oocc_heap_hi;

typedef struct Block Block;
struct Block {
    unsigned    Size;           /* The whole block, header included */
    Block*      Next;           /* The next free block (free blocks only) */
};

#define HDR             2u      /* The header kept in a block in use */
#ifdef __OOCC_LARGE__
#define MIN_BLOCK       6u      /* Room for a free block's next pointer, 4 bytes in the large model */
#else
#define MIN_BLOCK       4u      /* Room for a free block's next pointer */
#endif

static Block*   Free;           /* The free list, in address order */
static char*    Top;            /* The heap's end so far; 0 before first use */



static unsigned BlockSize (size_t Size)
/* The block that holds Size bytes; 0 if no block can */
{
    if (Size > 0xFFF0u) {
        return 0;
    }
    Size = (Size + HDR + 1) & ~1u;
    return Size < MIN_BLOCK? MIN_BLOCK : Size;
}



void* malloc (size_t Size)
{
    unsigned Need = BlockSize (Size);
    Block**  Link;
    Block*   B;

    if (Size == 0) {
        return 0;
    }
    if (Need == 0) {
        errno = ENOMEM;
        return 0;
    }
    if (Top == 0) {
        Top = oocc_heap_lo;
    }

    /* First fit from the free list */
    for (Link = &Free; (B = *Link) != 0; Link = &B->Next) {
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

    /* A new block from the top */
    if ((unsigned) (oocc_heap_hi - Top) < Need) {
        errno = ENOMEM;
        return 0;
    }
    B = (Block*) Top;
    B->Size = Need;
    Top += Need;
    return (char*) B + HDR;
}



void free (void* Ptr)
{
    Block*  B;
    Block*  Prev;               /* The free block before B, or 0 */
    Block*  Before;             /* The free block before Prev, or 0 */
    Block*  Next;               /* The free block after B, or 0 */

    if (Ptr == 0) {
        return;
    }
    B = (Block*) ((char*) Ptr - HDR);

    /* Find its place in the free list */
    Before = Prev = 0;
    for (Next = Free; Next != 0 && Next < B; Next = Next->Next) {
        Before = Prev;
        Prev = Next;
    }

    /* Join the next block */
    if (Next != 0 && (char*) B + B->Size == (char*) Next) {
        B->Size += Next->Size;
        Next = Next->Next;
    }
    B->Next = Next;

    /* Link it in, or join it to the previous block */
    if (Prev == 0) {
        Free = B;
    } else if ((char*) Prev + Prev->Size == (char*) B) {
        Prev->Size += B->Size;
        Prev->Next = B->Next;
        B = Prev;
        Prev = Before;
    } else {
        Prev->Next = B;
    }

    /* A free block at the top (the list's last) goes back to the heap */
    if ((char*) B + B->Size == Top) {
        Top = (char*) B;
        if (Prev == 0) {
            Free = 0;
        } else {
            Prev->Next = 0;
        }
    }
}



void* calloc (size_t Count, size_t Size)
{
    void*  Ptr;
    size_t Total = Count * Size;

    /* Two factors below 256 can't overflow: no divide for them (oocc#91) */
    if ((Count | Size) > 0xFF && Size != 0 && Total / Size != Count) {
        errno = ENOMEM;
        return 0;
    }
    Ptr = malloc (Total);
    if (Ptr != 0) {
        memset (Ptr, 0, Total);
    }
    return Ptr;
}



static void Trim (Block* B, unsigned Need)
/* Make B Need bytes long, giving back its end if that can be a block */
{
    if (B->Size - Need >= MIN_BLOCK) {
        Block* Rest = (Block*) ((char*) B + Need);
        Rest->Size = B->Size - Need;
        B->Size = Need;
        free ((char*) Rest + HDR);
    }
}



void* realloc (void* Ptr, size_t Size)
{
    void*    New;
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
    if ((Need = BlockSize (Size)) == 0) {
        errno = ENOMEM;
        return 0;
    }
    B = (Block*) ((char*) Ptr - HDR);
    if (B->Size >= Need) {
        Trim (B, Need);
        return Ptr;
    }

    /* Grow in place: into the top of the heap, or into a free block after it */
    if ((char*) B + B->Size == Top) {
        if ((unsigned) (oocc_heap_hi - (char*) B) >= Need) {
            B->Size = Need;
            Top = (char*) B + Need;
            return Ptr;
        }
    } else {
        for (Link = &Free; (N = *Link) != 0 && N < B; Link = &N->Next) {
        }
        if (N != 0 && (char*) B + B->Size == (char*) N && B->Size + N->Size >= Need) {
            *Link = N->Next;
            B->Size += N->Size;
            Trim (B, Need);
            return Ptr;
        }
    }

    /* Move it */
    New = malloc (Size);
    if (New != 0) {
        memcpy (New, Ptr, B->Size - HDR);
        free (Ptr);
    }
    return New;
}



int posix_memalign (void** MemPtr, size_t Align, size_t Size)
/* A block of Size bytes at a multiple of Align, a power of two; EINVAL for a
** bad alignment or a size of 0, as cc65's, and *MemPtr is 0 on any failure.
** The block is taken large enough to find an aligned start in it with room
** for a free block before it, which is given back, and then trimmed.
*/
{
    char*    Raw;
    char*    P;
    Block*   B;
    Block*   A;
    unsigned Need;

    *MemPtr = 0;
    if (Align == 0 || (Align & (Align - 1)) != 0 || Size == 0) {
        return EINVAL;
    }
    if (Size > 0xFFF0u - HDR - MIN_BLOCK || Align > 0xFFF0u - HDR - MIN_BLOCK - Size ||
        (Need = BlockSize (Size)) == 0 || (Raw = malloc (Size + Align + HDR + MIN_BLOCK)) == 0) {
        return ENOMEM;
    }

    /* The first aligned P with a gap before it of 0 or room for a block */
#ifdef __OOCC_LARGE__
    /* The low 16 bits are enough to align by (Align < 64K), through unsigned long: the bank isn't wanted */
    P = Raw + ((Align - ((unsigned) (unsigned long) Raw & (Align - 1))) & (Align - 1));
#else
    P = Raw + ((Align - ((unsigned) Raw & (Align - 1))) & (Align - 1));
#endif
    while (P != Raw && (unsigned) (P - Raw) < MIN_BLOCK) {
        P += Align;
    }
    B = (Block*) (Raw - HDR);
    if (P != Raw) {
        A = (Block*) (P - HDR);
        A->Size = B->Size - (unsigned) (P - Raw);
        B->Size = (unsigned) (P - Raw);
        free (Raw);
        B = A;
    }
    Trim (B, Need);
    *MemPtr = P;
    return 0;
}



size_t __heapmemavail (void)
{
    size_t  Sum;
    Block*  B;

    if (Top == 0) {
        Top = oocc_heap_lo;
    }
    Sum = (size_t) (oocc_heap_hi - Top);
    for (B = Free; B != 0; B = B->Next) {
        Sum += B->Size;
    }
    return Sum;
}



static size_t Usable (unsigned Bytes)
/* The largest request a block of at most Bytes satisfies */
{
    Bytes &= ~1u;
#ifdef __OOCC_LARGE__
    /* and malloc() takes (oocc C4(c) review F2): the large model's heap, a
    ** bank, has more than 0xFFF0 bytes; the small model's, in bank 0 beside
    ** the program and the stack, never has
    */
    if (Bytes < MIN_BLOCK) {
        return 0;
    }
    Bytes -= HDR;
    return Bytes > 0xFFF0u? 0xFFF0u : Bytes;
#else
    return Bytes < MIN_BLOCK? 0 : Bytes - HDR;
#endif
}



size_t __heapmaxavail (void)
{
    size_t  Max;
    Block*  B;

    if (Top == 0) {
        Top = oocc_heap_lo;
    }
    Max = Usable ((unsigned) (oocc_heap_hi - Top));
    for (B = Free; B != 0; B = B->Next) {
        if (Usable (B->Size) > Max) {
            Max = Usable (B->Size);
        }
    }
    return Max;
}

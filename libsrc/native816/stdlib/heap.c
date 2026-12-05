/*
** oocc: malloc(), calloc(), realloc() and free() for the native 65816 library
** (libsrc/native816), in place of PDCLib's dlmalloc, which is written for
** 32-bit and 64-bit machines.
**
** The heap lies between the end of BSS and the end of crt0's RAM
** (oocc_heap_lo and oocc_heap_hi, from crt0.s), below the stack. A block is a
** 2-byte size (the whole block's, even) and then the caller's bytes; a free
** block keeps a pointer to the next free one in its first 2 of them. The free
** list is kept in address order, and free() joins a block to its free
** neighbours and gives the top of the heap back.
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
#define MIN_BLOCK       4u      /* Room for a free block's next pointer */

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



void* realloc (void* Ptr, size_t Size)
{
    void*    New;
    unsigned Have;

    if (Ptr == 0) {
        return malloc (Size);
    }
    if (Size == 0) {
        free (Ptr);
        return 0;
    }
    Have = ((Block*) ((char*) Ptr - HDR))->Size - HDR;
    if (Size <= Have) {
        return Ptr;
    }
    New = malloc (Size);
    if (New != 0) {
        memcpy (New, Ptr, Have);
        free (Ptr);
    }
    return New;
}

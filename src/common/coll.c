/*****************************************************************************/
/*                                                                           */
/*                                  coll.c                                   */
/*                                                                           */
/*                        Collection (dynamic array)                         */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 2000-2011, Ullrich von Bassewitz                                      */
/*                Roemerstrasse 52                                           */
/*                D-70794 Filderstadt                                        */
/* EMail:         uz@cc65.org                                                */
/*                                                                           */
/*                                                                           */
/* Altered for oocc by Jefferson J Hunt @ OOE, 2026.                         */
/*                                                                           */
/* This software is provided 'as-is', without any expressed or implied       */
/* warranty.  In no event will the authors be held liable for any damages    */
/* arising from the use of this software.                                    */
/*                                                                           */
/* Permission is granted to anyone to use this software for any purpose,     */
/* including commercial applications, and to alter it and redistribute it    */
/* freely, subject to the following restrictions:                            */
/*                                                                           */
/* 1. The origin of this software must not be misrepresented; you must not   */
/*    claim that you wrote the original software. If you use this software   */
/*    in a product, an acknowledgment in the product documentation would be  */
/*    appreciated but is not required.                                       */
/* 2. Altered source versions must be plainly marked as such, and must not   */
/*    be misrepresented as being the original software.                      */
/* 3. This notice may not be removed or altered from any source              */
/*    distribution.                                                          */
/*                                                                           */
/*****************************************************************************/



#include <limits.h>
#include <stdlib.h>
#include <string.h>

/* common */
#include "abend.h"
#include "check.h"
#include "xmalloc.h"

/* cc65 */
#include "coll.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* An empty collection */
const Collection EmptyCollection = STATIC_COLLECTION_INITIALIZER;



/*****************************************************************************/
/*                             Helper functions                              */
/*****************************************************************************/



static void MoveItems (Collection* D, unsigned DI, const Collection* S,
                       unsigned SI, unsigned N)
/* oocc: move N items from index SI of S to index DI of D, as memmove moves
** them: D and S may be the same collection, and the two ranges may overlap.
** Either may be in chunks (COLL_CHUNK), so the items go a run at a time, no
** run crossing a chunk's end in either.
*/
{
    unsigned K;
    if (D->Size <= COLL_CHUNK && S->Size <= COLL_CHUNK) {
        /* Both one array */
        memmove (D->Items + DI, S->Items + SI, N * sizeof (void*));
    } else if (D != S || DI <= SI) {
        /* From the first item to the last */
        while (N > 0) {
            K = N;
            if (D->Size > COLL_CHUNK && COLL_CHUNK - (DI & (COLL_CHUNK - 1)) < K) {
                K = COLL_CHUNK - (DI & (COLL_CHUNK - 1));
            }
            if (S->Size > COLL_CHUNK && COLL_CHUNK - (SI & (COLL_CHUNK - 1)) < K) {
                K = COLL_CHUNK - (SI & (COLL_CHUNK - 1));
            }
            memmove (&COLL_ITEM (D, DI), &COLL_ITEM (S, SI), K * sizeof (void*));
            DI += K;
            SI += K;
            N  -= K;
        }
    } else {
        /* Up in the same collection: from the last item to the first */
        DI += N;
        SI += N;
        while (N > 0) {
            K = N;
            if (((DI - 1) & (COLL_CHUNK - 1)) + 1 < K) {
                K = ((DI - 1) & (COLL_CHUNK - 1)) + 1;
            }
            if (((SI - 1) & (COLL_CHUNK - 1)) + 1 < K) {
                K = ((SI - 1) & (COLL_CHUNK - 1)) + 1;
            }
            DI -= K;
            SI -= K;
            N  -= K;
            memmove (&COLL_ITEM (D, DI), &COLL_ITEM (S, SI), K * sizeof (void*));
        }
    }
}



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



Collection* InitCollection (Collection* C)
/* Initialize a collection and return it. */
{
    /* Intialize the fields. */
    C->Count = 0;
    C->Size  = 0;
    C->Items = 0;

    /* Return the new struct */
    return C;
}



void DoneCollection (Collection* C)
/* Free the data for a collection. This will not free the data contained in
** the collection.
*/
{
    /* Free the pointer array: in chunks, each chunk and their table */
    if (C->Size > COLL_CHUNK) {
        unsigned I;
        for (I = 0; I < (C->Size >> COLL_SHIFT); ++I) {
            xfree (C->Items[I]);
        }
    }
    xfree (C->Items);
}



Collection* NewCollection (void)
/* Create and return a new collection with the given initial size */
{
    /* Allocate memory, intialize the collection and return it */
    return InitCollection (xmalloc (sizeof (Collection)));
}



void FreeCollection (Collection* C)
/* Free a collection */
{
    /* Free the data */
    DoneCollection (C);

    /* Free the structure itself */
    xfree (C);
}



void CollGrow (Collection* C, unsigned Size)
/* Grow the collection C so it is able to hold Size items without a resize
** being necessary. This can be called for performance reasons if the number
** of items to be placed in the collection is known in advance.
*/
{
    void** NewItems;

    /* Ignore the call if the collection is already large enough */
    if (Size <= C->Size) {
        return;
    }

    if (Size <= COLL_CHUNK) {

        /* Grow the collection */
        C->Size = Size;
        NewItems = xmalloc (C->Size * sizeof (void*));
        memcpy (NewItems, C->Items, C->Count * sizeof (void*));
        xfree (C->Items);
        C->Items = NewItems;

    } else {

        /* oocc: in chunks of COLL_CHUNK items. The table is made again,
        ** longer; the chunks already there are kept, and an array becomes
        ** the first chunk.
        */
        unsigned Old = (C->Size > COLL_CHUNK)? (C->Size >> COLL_SHIFT) : 0;
        unsigned New = ((Size - 1) >> COLL_SHIFT) + 1;
        unsigned I;
        if (New > UINT_MAX / COLL_CHUNK) {
            AbEnd ("Out of memory - more than %u items in a collection",
                   (UINT_MAX / COLL_CHUNK) * COLL_CHUNK);
        }
        NewItems = xmalloc (New * sizeof (void*));
        if (Old > 0) {
            memcpy (NewItems, C->Items, Old * sizeof (void*));
        } else {
            NewItems[0] = xmalloc (COLL_CHUNK * sizeof (void*));
            memcpy (NewItems[0], C->Items, C->Count * sizeof (void*));
            Old = 1;
        }
        for (I = Old; I < New; ++I) {
            NewItems[I] = xmalloc (COLL_CHUNK * sizeof (void*));
        }
        xfree (C->Items);
        C->Items = NewItems;
        C->Size  = New * COLL_CHUNK;

    }
}



void CollInsert (Collection* C, void* Item, unsigned Index)
/* Insert the data at the given position in the collection */
{
    /* Check for invalid indices */
    PRECONDITION (Index <= C->Count);

    /* Grow the array if necessary */
    if (C->Count >= C->Size) {
        /* Must grow: doubled while one array, by a chunk after (oocc) */
        CollGrow (C, (C->Size == 0)? 4 :
                     (C->Size < COLL_CHUNK)? C->Size * 2 : C->Count + 1);
    }

    /* Move the existing elements if needed */
    if (C->Count != Index) {
        MoveItems (C, Index+1, C, Index, C->Count-Index);
    }
    ++C->Count;

    /* Store the new item */
    COLL_ITEM (C, Index) = Item;
}



int CollIndex (Collection* C, const void* Item)
/* Return the index of the given item in the collection. Return -1 if the
** item was not found in the collection.
*/
{
    /* Linear search: a chunk at a time, if in chunks (oocc) */
    unsigned I;
    unsigned Base;
    for (Base = 0; Base < C->Count; Base += COLL_CHUNK) {
        void** Items = &COLL_ITEM (C, Base);
        unsigned N = C->Count - Base;
        if (N > COLL_CHUNK) {
            N = COLL_CHUNK;
        }
        for (I = 0; I < N; ++I) {
            if (Item == Items[I]) {
                /* Found */
                return (int)(Base + I);
            }
        }
    }

    /* Not found */
    return -1;
}



void CollDelete (Collection* C, unsigned Index)
/* Remove the item with the given index from the collection. This will not
** free the item itself, just the pointer. All items with higher indices
** will get moved to a lower position.
*/
{
    /* Check the index */
    PRECONDITION (Index < C->Count);

    /* Remove the item pointer */
    --C->Count;
    MoveItems (C, Index, C, Index+1, C->Count-Index);
}



void CollDeleteItem (Collection* C, const void* Item)
/* Delete the item pointer from the collection. The item must be in the
** collection, otherwise FAIL will be called.
*/
{
    /* Get the index of the entry */
    int Index = CollIndex (C, Item);
    CHECK (Index >= 0);

    /* Delete the item with this index */
    --C->Count;
    MoveItems (C, Index, C, Index+1, C->Count-Index);
}



void CollReplaceExpand (Collection* C, void* Item, unsigned Index)
/* If Index is a valid index for the collection, replace the item at this
** position by the one passed. If the collection is too small, expand it,
** filling unused pointers with NULL, then add the new item at the given
** position.
*/
{
    if (Index < C->Count) {
        /* Collection is already large enough */
        COLL_ITEM (C, Index) = Item;
    } else {
        /* Must expand the collection: doubled while one array, to the
        ** index's chunk after (oocc)
        */
        unsigned Size = C->Size;
        if (Size == 0) {
            Size = 4;
        }
        while (Index >= Size && Size < COLL_CHUNK) {
            Size *= 2;
        }
        if (Index >= Size) {
            Size = Index + 1;
        }
        CollGrow (C, Size);

        /* Fill up unused slots with NULL */
        while (C->Count < Index) {
            COLL_ITEM (C, C->Count) = 0;
            ++C->Count;
        }

        /* Fill in the item */
        COLL_ITEM (C, C->Count) = Item;
        ++C->Count;
    }
}



void CollMove (Collection* C, unsigned OldIndex, unsigned NewIndex)
/* Move an item from one position in the collection to another. OldIndex
** is the current position of the item, NewIndex is the new index before
** the function has done it's work. Existing entries with indices NewIndex
** and up might be moved one position upwards.
*/
{
    /* Get the item; and, remove it from the collection */
    void* Item = CollAt (C, OldIndex);

    CollDelete (C, OldIndex);

    /* Correct NewIndex if needed */
    if (NewIndex > OldIndex) {
        /* Position has changed with removal */
        --NewIndex;
    }

    /* Now, insert it at the new position */
    CollInsert (C, Item, NewIndex);
}



void CollMoveMultiple (Collection* C, unsigned Start, unsigned Count, unsigned Target)
/* Move a range of items from one position to another. Start is the index
** of the first item to move, Count is the number of items and Target is
** the index of the target item. The item with the index Start will later
** have the index Target. All items with indices Target and above are moved
** to higher indices.
*/
{
    Collection TmpItems;

    /* Check the range */
    PRECONDITION (Start < C->Count && Start + Count <= C->Count && Target <= C->Count);

    /* Check for trivial parameters */
    if (Count == 0 || Start == Target) {
        return;
    }

    /* Allocate temporary storage for the items: a collection, in chunks
    ** if it must be (oocc)
    */
    InitCollection (&TmpItems);
    CollGrow (&TmpItems, Count);

    /* Copy the items we have to move to the temporary storage */
    MoveItems (&TmpItems, 0, C, Start, Count);

    /* Check if the range has to be moved upwards or downwards. Move the
    ** existing items to their final location, so that the space needed
    ** for the items now in temporary storage is unoccupied.
    */
    if (Target < Start) {

        /* Move downwards */
        MoveItems (C, Target+Count, C, Target, Start - Target);

    } else if (Target < Start + Count) {

        /* Target is inside range */
        FAIL ("Not supported");

    } else {

        /* Move upwards */
        unsigned ItemsToMove = (Target - Start - Count);
        MoveItems (C, Start, C, Target-ItemsToMove, ItemsToMove);

        /* Adjust the target index */
        Target -= Count;
    }

    /* Move the old items to their final location */
    MoveItems (C, Target, &TmpItems, 0, Count);

    /* Delete the temporary item space */
    DoneCollection (&TmpItems);
}



static void QuickSort (Collection* C, int Lo, int Hi,
                       int (*Compare) (void*, const void*, const void*),
                       void* Data)
/* Internal recursive sort function. */
{
    /* Quicksort (oocc: its items by COLL_ITEM, which knows chunks) */
    while (Hi > Lo) {
        int I = Lo + 1;
        int J = Hi;
        while (I <= J) {
            while (I <= J && Compare (Data, COLL_ITEM (C, Lo), COLL_ITEM (C, I)) >= 0) {
                ++I;
            }
            while (I <= J && Compare (Data, COLL_ITEM (C, Lo), COLL_ITEM (C, J)) < 0) {
                --J;
            }
            if (I <= J) {
                /* Swap I and J */
                void* Tmp = COLL_ITEM (C, I);
                COLL_ITEM (C, I) = COLL_ITEM (C, J);
                COLL_ITEM (C, J) = Tmp;
                ++I;
                --J;
            }
        }
        if (J != Lo) {
            /* Swap J and Lo */
            void* Tmp = COLL_ITEM (C, J);
            COLL_ITEM (C, J)  = COLL_ITEM (C, Lo);
            COLL_ITEM (C, Lo) = Tmp;
        }
        if (J > (Hi + Lo) / 2) {
            QuickSort (C, J + 1, Hi, Compare, Data);
            Hi = J - 1;
        } else {
            QuickSort (C, Lo, J - 1, Compare, Data);
            Lo = J + 1;
        }
    }
}



void CollTransfer (Collection* Dest, const Collection* Source)
/* Transfer all items from Source to Dest. Anything already in Dest is left
** untouched. The items in Source are not changed and are therefore in both
** Collections on return.
*/
{
    /* Be sure there's enough room in Dest */
    CollGrow (Dest, Dest->Count + Source->Count);

    /* Copy the items */
    MoveItems (Dest, Dest->Count, Source, 0, Source->Count);

    /* Bump the counter */
    Dest->Count += Source->Count;
}



void CollSort (Collection* C,
               int (*Compare) (void*, const void*, const void*),
               void* Data)
/* Sort the collection using the given compare function. The data pointer is
** passed as *first* element to the compare function, it's not used by the
** sort function itself. The other two pointer passed to the Compare function
** are pointers to objects.
*/
{
    if (C->Count > 1) {
        QuickSort (C, 0, C->Count-1, Compare, Data);
    }
}

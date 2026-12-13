/*****************************************************************************/
/*                                                                           */
/*                                hashfunc.c                                 */
/*                                                                           */
/*                              Hash functions                               */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 1998-2011, Ullrich von Bassewitz                                      */
/*                Roemerstrasse 52                                           */
/*                D-70794 Filderstadt                                        */
/* EMail:         uz@cc65.org                                                */
/*                                                                           */
/* Altered for oocc by Jefferson J Hunt @ OOE, 2026.                         */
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

/* common */
#include "hashfunc.h"



/* oocc: where unsigned has 16 bits (ca65 and ld65 built as OODOS programs,
** src/oodos-tools.sh), Jenkins' integer hash is done in unsigned long, and
** the string hashes rotate where they shifted, so that a string's first
** characters aren't shifted out by its sixth. Where unsigned has 32 bits or
** more, as on every host, the hashes are upstream's, unchanged.
*/
#if UINT_MAX < 0xFFFFFFFFUL
#define HASH_16
#endif



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



unsigned HashInt (unsigned V)
/* Return a hash value for the given integer. The function uses Robert
** Jenkins' 32 bit integer hash function taken from
**     http://www.concentric.net/~ttwang/tech/inthash.htm
** For 16 bit integers, the function may be suboptimal.
*/
{
#ifdef HASH_16
   return HashLong (V);
#else
   V = (V + 0x7ed55d16) + (V << 12);
   V = (V ^ 0xc761c23c) ^ (V >> 19);
   V = (V + 0x165667b1) + (V << 5);
   V = (V + 0xd3a2646c) ^ (V << 9);
   V = (V + 0xfd7046c5) + (V << 3);
   V = (V ^ 0xb55a4f09) ^ (V >> 16);
   return V;
#endif
}



unsigned HashLong (unsigned long V)
/* oocc: a hash value for V's low 32 bits, for a key that needs more bits than
** unsigned may have. Where unsigned has 32 bits it is HashInt's. Where it has
** 16, it is the same Jenkins hash done in unsigned long (32 bits there),
** modulo 65,162: 62 times 1,051, the slots of ca65's tables of line infos and
** spans, its users, so that each key is in the slot it has on a host. ca65
** numbers its line infos in the order it walks their table, so an object
** made with a 16-bit unsigned is then the host's, byte for byte.
*/
{
#ifdef HASH_16
   V = (V + 0x7ed55d16UL) + (V << 12);
   V = (V ^ 0xc761c23cUL) ^ (V >> 19);
   V = (V + 0x165667b1UL) + (V << 5);
   V = (V + 0xd3a2646cUL) ^ (V << 9);
   V = (V + 0xfd7046c5UL) + (V << 3);
   V = (V ^ 0xb55a4f09UL) ^ (V >> 16);
   return (unsigned) ((V & 0xFFFFFFFFUL) % 65162UL);
#else
   return HashInt ((unsigned) V);
#endif
}



unsigned HashStr (const char* S)
/* Return a hash value for the given string */
{
    unsigned L, H;

    /* Do the hash */
    H = L = 0;
    while (*S) {
#ifdef HASH_16
        H = (((H << 3) | (H >> (sizeof (H) * CHAR_BIT - 3))) ^
             ((unsigned char) *S++)) + L++;
#else
        H = ((H << 3) ^ ((unsigned char) *S++)) + L++;
#endif
    }
    return H;
}



unsigned HashBuf (const StrBuf* S)
/* Return a hash value for the given string buffer */
{
    unsigned I, L, H;

    /* Do the hash */
    H = L = 0;
    for (I = 0; I < SB_GetLen (S); ++I) {
#ifdef HASH_16
        H = (((H << 3) | (H >> (sizeof (H) * CHAR_BIT - 3))) ^
             ((unsigned char) SB_AtUnchecked (S, I))) + L++;
#else
        H = ((H << 3) ^ ((unsigned char) SB_AtUnchecked (S, I))) + L++;
#endif
    }
    return H;
}

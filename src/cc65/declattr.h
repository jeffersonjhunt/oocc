/*****************************************************************************/
/*                                                                           */
/*                                declattr.h                                 */
/*                                                                           */
/*                           Declarator attributes                           */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 1998-2009, Ullrich von Bassewitz                                      */
/*                Roemerstrasse 52                                           */
/*                D-70794 Filderstadt                                        */
/* EMail:         uz@cc65.org                                                */
/*                                                                           */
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



#ifndef DECLATTR_H
#define DECLATTR_H



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



/* Forward */
struct Declarator;

/* Supported attribute types */
typedef enum {
    atNoReturn,                 /* Function does not return */
    atUnused,                   /* Symbol is unused - don't warn */
    atFormat,                   /* oocc#120: format (printf or scanf, N, M) */
    atConstructor,              /* oocc#116: run by the start-up, before main() */
} DeclAttrType;

/* oocc#120: the archetypes of atFormat */
#define FMT_PRINTF      0
#define FMT_SCANF       1

/* An actual attribute description */
typedef struct DeclAttr DeclAttr;
struct DeclAttr {
    DeclAttrType                AttrType;       /* Type of attribute */
    unsigned                    FmtKind;        /* atFormat: FMT_PRINTF or FMT_SCANF */
    unsigned                    FmtArg;         /* atFormat: the format's argument, from 1 */
    unsigned                    FirstArg;       /* atFormat: the first it formats, 0 for a va_list */
};



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



void ParseAttribute (struct Declarator* D);
/* Parse an additional __attribute__ modifier */



/* End of declattr.h */

#endif

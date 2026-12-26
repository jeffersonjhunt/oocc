/*****************************************************************************/
/*                                                                           */
/*                                  ival.c                                   */
/*                                                                           */
/*      oocc: the type of the compiler's integer constants (oocc#123)       */
/*                                                                           */
/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE,                          */
/* under the zlib licence (LICENSE).                                         */
/*                                                                           */
/*****************************************************************************/



/* common */
#include "strutil.h"

/* cc65 */
#include "ival.h"



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



/* The buffers IValStr and UIValStr use in turn: 21 digits and a sign */
#define IVALSTR_BUFS    4
static char IValBuf[IVALSTR_BUFS][24];
static unsigned IValNext;



const char* IValStr (IValT V)
/* V in decimal (common's FmtIVal), in one of a few static buffers used in
** turn, for a message that prints a value: a message may print up to four
** before the first is reused
*/
{
    char* B = IValBuf[IValNext];
    IValNext = (IValNext + 1) % IVALSTR_BUFS;
    return FmtIVal (B, sizeof (IValBuf[0]), V);
}



const char* UIValStr (UIValT V)
/* The same, unsigned */
{
    char* B = IValBuf[IValNext];
    IValNext = (IValNext + 1) % IVALSTR_BUFS;
    return FmtUIVal (B, sizeof (IValBuf[0]), V);
}

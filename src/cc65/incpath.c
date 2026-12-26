/*****************************************************************************/
/*                                                                           */
/*                                 incpath.c                                 */
/*                                                                           */
/*                      Include path handling for cc65                       */
/*                                                                           */
/*                                                                           */
/*                                                                           */
/* (C) 2000-2013, Ullrich von Bassewitz                                      */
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



/* cc65 */
#include "incpath.h"



/*****************************************************************************/
/*                                   Data                                    */
/*****************************************************************************/



SearchPaths*    SysIncSearchPath;       /* System include path */
SearchPaths*    UsrIncSearchPath;       /* User include path */
SearchPaths*    StdIncSearchPath;       /* oocc: the library's own folders */



/*****************************************************************************/
/*                                   Code                                    */
/*****************************************************************************/



void InitIncludePaths (void)
/* Initialize the include path search list */
{
    /* Create the search path lists */
    SysIncSearchPath = NewSearchPath ();
    UsrIncSearchPath = NewSearchPath ();
    StdIncSearchPath = NewSearchPath ();
}



void FinishIncludePaths (void)
/* Finish creating the include path search lists. */
{
    /* oocc: the native library's headers (OOCLib's, and the few of cc65's
    ** it keeps) are in include/, for every target (plans/clean-fork.md,
    ** unit 5; until then OODOS programs searched include/native816 first)
    */

    /* Add specific paths from the environment */
    AddSearchPathFromEnv (SysIncSearchPath, "OOCC_INC");
    AddSearchPathFromEnv (UsrIncSearchPath, "OOCC_INC");

    /* Add paths relative to a main directory defined in an env. var. */
    AddSubSearchPathFromEnv (SysIncSearchPath, "OOCC_HOME", "include");

    /* Add some compiled-in search paths if defined at compile time. */
#if defined(OOCC_INC) && !defined(_WIN32) && !defined(_AMIGA)
    AddSearchPath (SysIncSearchPath, OOCC_INC);
#endif

    /* Add paths relative to the parent directory of the Windows binary. */
    AddSubSearchPathFromBin (SysIncSearchPath, "include");

    /* oocc (oocc#216, review R216-1): the same folders again, those the
    ** compiler finds for itself and not those -I gives, for telling a system
    ** header (input.c, IsSystemInputFile), as gcc does
    */
    AddSearchPathFromEnv (StdIncSearchPath, "OOCC_INC");
    AddSubSearchPathFromEnv (StdIncSearchPath, "OOCC_HOME", "include");
#if defined(OOCC_INC) && !defined(_WIN32) && !defined(_AMIGA)
    AddSearchPath (StdIncSearchPath, OOCC_INC);
#endif
    AddSubSearchPathFromBin (StdIncSearchPath, "include");
}

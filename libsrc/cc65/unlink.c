/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc: unistd.h's unlink() over the system layer, which remove() calls, a module of its own (misc.c's until
** oocc#174), so remove() brings no close(). oodos.lib has its own (libsrc/oodos/unlink.c).
*/
#include "oocc_sys.h"

int unlink (const char* name)
{
    return _oocc_remove (name);
}

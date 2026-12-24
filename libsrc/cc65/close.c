/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc: unistd.h's close() over the system layer, a module of its own (misc.c's until oocc#174), so a program with
** its own close() links beside the library's remove(). oodos.lib has its own (libsrc/oodos/close.c).
*/
#include "oocc_sys.h"

int close (int fd)
{
    return _oocc_close (fd);
}

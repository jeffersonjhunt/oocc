/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: isatty() under OODOS 2.x (<unistd.h>). fds 0, 1 and 2 are the
** console unless OODOS has the stream redirected to a file (PROC_STDIO,
** OODOS 2.3, asked with nothing to set: before 2.3 there is no redirection,
** and its E_NOFUNC means the console); a file's fd is no terminal. 1 for the
** console; else 0, and errno ENOTTY (EBADF for a negative fd).
*/

#include <errno.h>
#include <unistd.h>
#include <oodos.h>



int isatty (int Fd)
{
    struct oodos_proc_stdio B;
    unsigned S;
    unsigned E;

    if (Fd < 0) {
        errno = EBADF;
        return 0;
    }
    if (Fd <= 2) {
        B.len = sizeof (B);
        B.flags = 0;
        E = oodos_callp (PROC_STDIO, &B);
        if (E == E_NOFUNC) {
            return 1;
        }
        if (E == 0) {
            S = Fd == 0? B.in : Fd == 1? B.out : B.err;
            if (S == PROC_CONSOLE) {
                return 1;
            }
        }
    }
    errno = ENOTTY;
    return 0;
}

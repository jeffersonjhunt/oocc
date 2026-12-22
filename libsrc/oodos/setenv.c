/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: setenv() and unsetenv() under OODOS 2.x (<stdlib.h>, POSIX's;
** oocc#158), by PROC_ENVSET (OODOS 2.14): a variable of the program's own
** environment set or removed. The program's children get a copy of it at
** their load; its caller's is never changed. getenv.c's copy is dropped after
** a change, so a pointer getenv() gave before it is no longer valid (POSIX
** allows this).
**
** EINVAL for a name that is empty or has an '=' (POSIX's), or that OODOS
** refuses (letters, digits and '_', not starting with a digit, at most
** ENV_NAME_MAX), or a value over ENV_VALUE_MAX; ENOMEM if the environment
** would pass ENV_MAX, or OODOS has no memory for it; ENOSYS on an OODOS before
** 2.14. On an error the environment is as it was. Removing a name that isn't
** set isn't an error.
*/

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <oodos.h>
#include "oodos_lib.h"

void __oodos_envdrop (void);    /* getenv.c */



static int Set (const char* Name, const char* Value)
/* Name set to Value, or removed if Value is 0: 0, else -1 and errno */
{
    struct oodos_proc_env B;
    unsigned E;

    if (Name == 0 || *Name == 0 || strchr (Name, '=') != 0) {
        errno = EINVAL;
        return -1;
    }
    B.len = sizeof (B);
    B.cap = 0;
    B.name = Name;
    B.buf = (char*) Value;
    E = oodos_callp (PROC_ENVSET, &B);
    if (E == 0) {
        __oodos_envdrop ();
        return 0;
    }
    if (E == E_FULL) {
        errno = ENOMEM;
        return -1;
    }
    if (E == E_NOFUNC) {
        errno = ENOSYS;
        return -1;
    }
    return __oodos_fail (E);
}



int setenv (const char* Name, const char* Value, int Overwrite)
{
    if (Value == 0) {
        errno = EINVAL;
        return -1;
    }
    if (!Overwrite && Name != 0 && *Name != 0 && strchr (Name, '=') == 0 && getenv (Name) != 0) {
        return 0;
    }
    return Set (Name, Value);
}



int unsetenv (const char* Name)
{
    return Set (Name, 0);
}

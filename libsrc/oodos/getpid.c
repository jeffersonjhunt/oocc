/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: getpid() under OODOS 2.x (<unistd.h>): the process ID OODOS started
** the program with, as crt0 keeps it (the same PROC_SELF gives).
*/

#include <unistd.h>
#include <oodos.h>



pid_t getpid (void)
{
    return (pid_t) oodos_pid;
}

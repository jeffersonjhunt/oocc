/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: <process.h>, a program run and waited for, as DOS and Windows
** compilers' libraries have it (cl65 runs the compiler, assembler and linker
** by spawnvp where there is one). Built for OODOS 2.x (oodos.lib;
** libsrc/oodos/spawn.c), by PROC_RUN: P_WAIT is the only mode.
*/

#ifndef _PROCESS_H
#define _PROCESS_H

#define P_WAIT          0

int spawnv (int mode, const char* path, char* const argv[]);
/* Run path with argv[1] on as its command line and wait for its end: its
** exit code, or -1 and errno
*/

int spawnvp (int mode, const char* file, char* const argv[]);
/* The same, file looked for as OODOS's shell looks for a command: a name
** with ':' or '/' as it is, any other in PATH's folders alone (from OODOS
** 2.15's shell; with PATH unset or empty, ENOENT)
*/

#endif

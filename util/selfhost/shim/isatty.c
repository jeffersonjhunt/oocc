/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc on the OO-2, a study (plans/oocc-on-oo2.md): isatty(), which
** <unistd.h> declares and OOCLib doesn't define, and common/consprop.c calls.
** Never a terminal, so the tools print no colours.
*/



int isatty (int Fd)
/* 0: no handle is a terminal */
{
    (void) Fd;
    return 0;
}

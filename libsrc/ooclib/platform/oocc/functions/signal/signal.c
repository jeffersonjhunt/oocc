/* signal( int, void (*)( int ) )

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#include <signal.h>

#ifndef REGTEST

#include <stdlib.h>

void ( *_OOCLIB_sigabrt )( int ) = SIG_DFL;
void ( *_OOCLIB_sigfpe )( int )  = SIG_DFL;
void ( *_OOCLIB_sigill )( int )  = SIG_DFL;
void ( *_OOCLIB_sigint )( int )  = SIG_DFL;
void ( *_OOCLIB_sigsegv )( int ) = SIG_DFL;
void ( *_OOCLIB_sigterm )( int ) = SIG_DFL;

void ( *signal( int sig, void ( *func )( int ) ) )( int )
{
    void ( *oldhandler )( int );

    if ( sig <= 0 || func == SIG_ERR )
    {
        return SIG_ERR;
    }

    switch ( sig )
    {
        case SIGABRT:
            oldhandler = _OOCLIB_sigabrt;
            _OOCLIB_sigabrt = func;
            break;

        case SIGFPE:
            oldhandler = _OOCLIB_sigfpe;
            _OOCLIB_sigfpe = func;
            break;

        case SIGILL:
            oldhandler = _OOCLIB_sigill;
            _OOCLIB_sigill = func;
            break;

        case SIGINT:
            oldhandler = _OOCLIB_sigint;
            _OOCLIB_sigint = func;
            break;

        case SIGSEGV:
            oldhandler = _OOCLIB_sigsegv;
            _OOCLIB_sigsegv = func;
            break;

        case SIGTERM:
            oldhandler = _OOCLIB_sigterm;
            _OOCLIB_sigterm = func;
            break;

        default:
            /* The standard calls for an unspecified "positive value".
               Copying Linux' behaviour of setting EINVAL.
            */
            *_OOCLIB_errno_func() = _OOCLIB_EINVAL;
            return SIG_ERR;
    }

    return oldhandler;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* Testing covered by raise.c */
    return TEST_RESULTS;
}

#endif

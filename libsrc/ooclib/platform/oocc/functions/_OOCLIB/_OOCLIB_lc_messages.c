/* _OOCLIB_lc_messages

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

/* oocc: the "C" locale's strerror() and perror() messages.
   It was part of _OOCLIB_stdinit.c, which held all of the C locale's data
   with the standard streams; split out so that a program pays only for what
   it uses (plans/lean-start.md, the owner's answer 4): a program that calls
   isdigit() doesn't get the stream buffers, and one that writes a stream
   doesn't get the strerror() messages.
*/

#include <locale.h>

#ifndef REGTEST

struct _OOCLIB_lc_messages_t _OOCLIB_lc_messages_C =
{
    0,
    /* _OOCLIB_errno_texts */
    {
        /* unknown error   */ ( char * )"unknown error",
        /* EPERM           */ ( char * )"EPERM (Operation not permitted)",
        /* ENOENT          */ ( char * )"ENOENT (No such file or directory)",
        /* ESRCH           */ ( char * )"ESRCH (No such process)",
        /* EINTR           */ ( char * )"EINTR (Interrupted function)",
        /* EIO             */ ( char * )"EIO (I/O error)",
        /* ENXIO           */ ( char * )"ENXIO (No such device or address)",
        /* E2BIG           */ ( char * )"E2BIG (Argument list too long)",
        /* ENOEXEC         */ ( char * )"ENOEXEC (Executable file format error)",
        /* EBADF           */ ( char * )"EBADF (Bad file descriptor)",
        /* ECHILD          */ ( char * )"ECHILD (No child processes)",
        /* EAGAIN          */ ( char * )"EAGAIN (Resource unavailable, try again)",
        /* ENOMEM          */ ( char * )"ENOMEM (Not enough space)",
        /* EACCES          */ ( char * )"EACCES (Permission denied)",
        /* EFAULT          */ ( char * )"EFAULT (Bad address)",
        /* unknown error   */ ( char * )"unknown error",
        /* EBUSY           */ ( char * )"EBUSY (Device or resource busy)",
        /* EEXIST          */ ( char * )"EEXIST (File exists)",
        /* EXDEV           */ ( char * )"EXDEV (Cross-device link)",
        /* ENODEV          */ ( char * )"ENODEV (No such device)",
        /* ENOTDIR         */ ( char * )"ENOTDIR (Not a directory)",
        /* EISDIR          */ ( char * )"EISDIR (Is a directory)",
        /* EINVAL          */ ( char * )"EINVAL (Invalid argument)",
        /* ENFILE          */ ( char * )"ENFILE (Too many files open in system)",
        /* EMFILE          */ ( char * )"EMFILE (File descriptor value too large)",
        /* ENOTTY          */ ( char * )"ENOTTY (Inappropriate I/O control operation)",
        /* ETXTBSY         */ ( char * )"ETXTBSY (Text file busy)",
        /* EFBIG           */ ( char * )"EFBIG (File too large)",
        /* ENOSPC          */ ( char * )"ENOSPC (No space left on device)",
        /* ESPIPE          */ ( char * )"ESPIPE (Invalid seek)",
        /* EROFS           */ ( char * )"EROFS (Read-only file system)",
        /* EMLINK          */ ( char * )"EMLINK (Too many links)",
        /* EPIPE           */ ( char * )"EPIPE (Broken pipe)",
        /* EDOM            */ ( char * )"EDOM (Mathematics argument out of domain of function)",
        /* ERANGE          */ ( char * )"ERANGE (Result too large)",
        /* EDEADLK         */ ( char * )"EDEADLK (Resource deadlock would occur)",
        /* ENAMETOOLONG    */ ( char * )"ENAMETOOLONG (Filename too long)",
        /* ENOLCK          */ ( char * )"ENOLCK (No locks available)",
        /* ENOSYS          */ ( char * )"ENOSYS (Function not supported)",
        /* ENOTEMPTY       */ ( char * )"ENOTEMPTY (Directory not empty)",
        /* ELOOP           */ ( char * )"ELOOP (Too many levels of symbolic links)",
        /* unknown error   */ ( char * )"unknown error",
        /* ENOMSG          */ ( char * )"ENOMSG (No message of the desired type)",
        /* EIDRM           */ ( char * )"EIDRM (Identifier removed)",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* ENOSTR          */ ( char * )"ENOSTR (Not a STREAM)",
        /* ENODATA         */ ( char * )"ENODATA (No message is available on the STREAM head read queue)",
        /* ETIME           */ ( char * )"ETIME (Stream ioctl() timeout)",
        /* ENOSR           */ ( char * )"ENOSR (No STREAM resources)",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* ENOLINK         */ ( char * )"ENOLINK (Link has been severed)",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* EPROTO          */ ( char * )"EPROTO (Protocol error)",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* EBADMSG         */ ( char * )"EBADMSG (Bad message)",
        /* EOVERFLOW       */ ( char * )"EOVERFLOW (Value too large to be stored in data type)",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* EILSEQ          */ ( char * )"EILSEQ (Illegal byte sequence)",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* ENOTSOCK        */ ( char * )"ENOTSOCK (Not a socket)",
        /* EDESTADDRREQ    */ ( char * )"EDESTADDRREQ (Destination address required)",
        /* EMSGSIZE        */ ( char * )"EMSGSIZE (Message too large)",
        /* EPROTOTYPE      */ ( char * )"EPROTOTYPE (Protocol wrong type for socket)",
        /* ENOPROTOOPT     */ ( char * )"ENOPROTOOPT (Protocol not available)",
        /* EPROTONOSUPPORT */ ( char * )"EPROTONOSUPPORT (Protocol not supported)",
        /* unknown error   */ ( char * )"unknown error",
        /* ENOTSUP         */ ( char * )"ENOTSUP (Not supported)",
        /* unknown error   */ ( char * )"unknown error",
        /* EAFNOSUPPORT    */ ( char * )"EAFNOSUPPORT (Address family not supported)",
        /* EADDRINUSE      */ ( char * )"EADDRINUSE (Address in use)",
        /* EADDRNOTAVAIL   */ ( char * )"EADDRNOTAVAIL (Address not available)",
        /* ENETDOWN        */ ( char * )"ENETDOWN (Network is down)",
        /* ENETUNREACH     */ ( char * )"ENETUNREACH (Network unreachable)",
        /* ENETRESET       */ ( char * )"ENETRESET (Connection aborted by network)",
        /* ECONNABORTED    */ ( char * )"ECONNABORTED (Connection aborted)",
        /* ECONNRESET      */ ( char * )"ECONNRESET (Connection reset)",
        /* ENOBUFS         */ ( char * )"ENOBUFS (No buffer space available)",
        /* EISCONN         */ ( char * )"EISCONN (Socket is connected)",
        /* ENOTCONN        */ ( char * )"ENOTCONN (The socket is not connected)",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* ETIMEDOUT       */ ( char * )"ETIMEDOUT (Connection timed out)",
        /* ECONNREFUSED    */ ( char * )"ECONNREFUSED (Connection refused)",
        /* unknown error   */ ( char * )"unknown error",
        /* EHOSTUNREACH    */ ( char * )"EHOSTUNREACH (Host is unreachable)",
        /* EALREADY        */ ( char * )"EALREADY (Connection already in progress)",
        /* EINPROGRESS     */ ( char * )"EINPROGRESS (Operation in progress)",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* ECANCELED       */ ( char * )"ECANCELED (Operation canceled)",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* unknown error   */ ( char * )"unknown error",
        /* EOWNERDEAD      */ ( char * )"EOWNERDEAD (Previous owner died)",
        /* ENOTRECOVERABLE */ ( char * )"ENOTRECOVERABLE (State not recoverable)",
    }
};

struct _OOCLIB_lc_messages_t * _OOCLIB_lc_messages = &_OOCLIB_lc_messages_C;

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* Testing covered by the drivers of the functions that read it. */
    return TEST_RESULTS;
}

#endif

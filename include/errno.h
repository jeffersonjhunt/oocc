/* Errors <errno.h>

   This file is part of the Public Domain C Library (PDCLib).
   Permission is granted to use, modify, and / or redistribute at will.
   Derived from PDCLib (CC0), https://github.com/DevSolar/pdclib; part of OOCLib, oocc. */

#ifndef _OOCLIB_ERRNO_H
#define _OOCLIB_ERRNO_H _OOCLIB_ERRNO_H

#ifdef __cplusplus
extern "C" {
#endif

#include "ooclib/_OOCLIB_lib_ext1.h"
#include "ooclib/_OOCLIB_internal.h"

/* FIXME: With <threads.h>, this needs to be in thread-specific storage. */
#define errno (*_OOCLIB_errno_func())

/* C only requires the following three */

/* Result too large */
#define ERANGE          _OOCLIB_ERANGE
/* Mathematics argument out of domain of function */
#define EDOM            _OOCLIB_EDOM
/* Illegal byte sequence */
#define EILSEQ          _OOCLIB_EILSEQ

/* C++ additionally requires the folloing */

/* Argument list too long */
#define E2BIG           _OOCLIB_E2BIG
/* Permission denied */
#define EACCES          _OOCLIB_EACCES
/* Address in use */
#define EADDRINUSE      _OOCLIB_EADDRINUSE
/* Address not available */
#define EADDRNOTAVAIL   _OOCLIB_EADDRNOTAVAIL
/* Address family not supported */
#define EAFNOSUPPORT    _OOCLIB_EAFNOSUPPORT
/* Resource unavailable, try again */
#define EAGAIN          _OOCLIB_EAGAIN
/* Connection already in progress */
#define EALREADY        _OOCLIB_EALREADY
/* Bad file descriptor */
#define EBADF           _OOCLIB_EBADF
/* Bad message */
#define EBADMSG         _OOCLIB_EBADMSG
/* Device or resource busy */
#define EBUSY           _OOCLIB_EBUSY
/* Operation canceled */
#define ECANCELED       _OOCLIB_ECANCELED
/* No child processes */
#define ECHILD          _OOCLIB_ECHILD
/* Connection aborted */
#define ECONNABORTED    _OOCLIB_ECONNABORTED
/* Connection refused */
#define ECONNREFUSED    _OOCLIB_ECONNREFUSED
/* Connection reset */
#define ECONNRESET      _OOCLIB_ECONNRESET
/* Resource deadlock would occur */
#define EDEADLK         _OOCLIB_EDEADLK
/* Destination address required */
#define EDESTADDRREQ    _OOCLIB_EDESTADDRREQ
/* File exists */
#define EEXIST          _OOCLIB_EEXIST
/* Bad address */
#define EFAULT          _OOCLIB_EFAULT
/* File too large */
#define EFBIG           _OOCLIB_EFBIG
/* Host is unreachable */
#define EHOSTUNREACH    _OOCLIB_EHOSTUNREACH
/* Identifier removed */
#define EIDRM           _OOCLIB_EIDRM
/* Operation in progress */
#define EINPROGRESS     _OOCLIB_EINPROGRESS
/* Interrupted function */
#define EINTR           _OOCLIB_EINTR
/* Invalid argument */
#define EINVAL          _OOCLIB_EINVAL
/* I/O error */
#define EIO             _OOCLIB_EIO
/* Socket is connected */
#define EISCONN         _OOCLIB_EISCONN
/* Is a directory */
#define EISDIR          _OOCLIB_EISDIR
/* Too many levels of symbolic links */
#define ELOOP           _OOCLIB_ELOOP
/* File descriptor value too large */
#define EMFILE          _OOCLIB_EMFILE
/* Too many links */
#define EMLINK          _OOCLIB_EMLINK
/* Message too large */
#define EMSGSIZE        _OOCLIB_EMSGSIZE
/* Filename too long */
#define ENAMETOOLONG    _OOCLIB_ENAMETOOLONG
/* Network is down */
#define ENETDOWN        _OOCLIB_ENETDOWN
/* Connection aborted by network */
#define ENETRESET       _OOCLIB_ENETRESET
/* Network unreachable */
#define ENETUNREACH     _OOCLIB_ENETUNREACH
/* Too many files open in system */
#define ENFILE          _OOCLIB_ENFILE
/* No buffer space available */
#define ENOBUFS         _OOCLIB_ENOBUFS
/* No message is available on the STREAM head read queue */
#define ENODATA         _OOCLIB_ENODATA
/* No such device */
#define ENODEV          _OOCLIB_ENODEV
/* No such file or directory */
#define ENOENT          _OOCLIB_ENOENT
/* Executable file format error */
#define ENOEXEC         _OOCLIB_ENOEXEC
/* No locks available */
#define ENOLCK          _OOCLIB_ENOLCK
/* Link has been severed */
#define ENOLINK         _OOCLIB_ENOLINK
/* Not enough space */
#define ENOMEM          _OOCLIB_ENOMEM
/* No message of the desired type */
#define ENOMSG          _OOCLIB_ENOMSG
/* Protocol not available */
#define ENOPROTOOPT     _OOCLIB_ENOPROTOOPT
/* No space left on device */
#define ENOSPC          _OOCLIB_ENOSPC
/* No STREAM resources */
#define ENOSR           _OOCLIB_ENOSR
/* Not a STREAM */
#define ENOSTR          _OOCLIB_ENOSTR
/* Function not supported */
#define ENOSYS          _OOCLIB_ENOSYS
/* The socket is not connected */
#define ENOTCONN        _OOCLIB_ENOTCONN
/* Not a directory */
#define ENOTDIR         _OOCLIB_ENOTDIR
/* Directory not empty */
#define ENOTEMPTY       _OOCLIB_ENOTEMPTY
/* State not recoverable */
#define ENOTRECOVERABLE _OOCLIB_ENOTRECOVERABLE
/* Not a socket */
#define ENOTSOCK        _OOCLIB_ENOTSOCK
/* Not supported */
#define ENOTSUP         _OOCLIB_ENOTSUP
/* Inappropriate I/O control operation */
#define ENOTTY          _OOCLIB_ENOTTY
/* No such device or address */
#define ENXIO           _OOCLIB_ENXIO
/* Operation not supported on socket */
#define EOPNOTSUPP      _OOCLIB_EOPNOTSUPP
/* Value too large to be stored in data type */
#define EOVERFLOW       _OOCLIB_EOVERFLOW
/* Previous owner died */
#define EOWNERDEAD      _OOCLIB_EOWNERDEAD
/* Operation not permitted */
#define EPERM           _OOCLIB_EPERM
/* Broken pipe */
#define EPIPE           _OOCLIB_EPIPE
/* Protocol error */
#define EPROTO          _OOCLIB_EPROTO
/* Protocol not supported */
#define EPROTONOSUPPORT _OOCLIB_EPROTONOSUPPORT
/* Protocol wrong type for socket */
#define EPROTOTYPE      _OOCLIB_EPROTOTYPE
/* Read-only file system */
#define EROFS           _OOCLIB_EROFS
/* Invalid seek */
#define ESPIPE          _OOCLIB_ESPIPE
/* No such process */
#define ESRCH           _OOCLIB_ESRCH
/* Stream ioctl() timeout */
#define ETIME           _OOCLIB_ETIME
/* Connection timed out */
#define ETIMEDOUT       _OOCLIB_ETIMEDOUT
/* Text file busy */
#define ETXTBSY         _OOCLIB_ETXTBSY
/* Operation would block */
#define EWOULDBLOCK     _OOCLIB_EWOULDBLOCK
/* Cross-device link */
#define EXDEV           _OOCLIB_EXDEV

/* Annex K -- Bounds-checking interfaces */

#if ( __STDC_WANT_LIB_EXT1__ + 0 ) != 0
#ifndef _OOCLIB_ERRNO_T_DEFINED
#define _OOCLIB_ERRNO_T_DEFINED _OOCLIB_ERRNO_T_DEFINED
typedef int errno_t;
#endif
#endif

/* Extension hook for downstream projects that want to have non-standard
   extensions to standard headers.
*/
#ifdef _OOCLIB_EXTEND_ERRNO_H
#include _OOCLIB_EXTEND_ERRNO_H
#endif

#ifdef __cplusplus
}
#endif

#endif

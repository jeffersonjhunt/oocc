/* _OOCLIB_readlarge( struct _OOCLIB_file_t *, char *, size_t ) and
   _OOCLIB_writelarge( struct _OOCLIB_file_t *, const char *, size_t )

   oocc#177, the native 65816 platform (libsrc/): fread()'s and fwrite()'s
   requests at least as large as the stream's buffer, moved straight between
   the caller's memory and the file by the system layer's calls (under OODOS,
   FS_READ and FS_WRITE, which move the bytes by DMA), not copied through the
   buffer by the CPU. Written for oocc; part of OOCLib, oocc (zlib licence,
   LICENSE). */

#include <stdio.h>
#include <string.h>

#ifndef REGTEST

#include "ooclib/_OOCLIB_glue.h"
#include "oocc_sys.h"

/* The bytes from Addr on that are in its bank, up to N: a system call refuses
   a buffer that crosses one. A request is at most 65,535 bytes (size_t), so
   it is at most two pieces. In MEDIUM, C's data is one bank: one piece. */
static unsigned InBank( unsigned long Addr, _OOCLIB_size_t N )
{
    unsigned long Room = 0x10000UL - ( Addr & 0xFFFFUL );
    return ( N < Room ) ? N : ( unsigned )Room;
}

/* N bytes from From to the address To, split where To's bank ends (a C step
   wraps within its bank: spec/abi-65816.md 9.5) */
static void CopyTo( unsigned long To, const char * From, _OOCLIB_size_t N )
{
    unsigned K = InBank( To, N );
    memcpy( ( char * )To, From, K );
    if ( K < N )
    {
        memcpy( ( char * )( To + K ), From + K, N - K );
    }
}

_OOCLIB_size_t _OOCLIB_readlarge( struct _OOCLIB_file_t * stream, char * dest, _OOCLIB_size_t total )
{
    unsigned long At = ( unsigned long )dest;
    _OOCLIB_size_t done = 0;
    _OOCLIB_size_t n;
    long rc;

    /* ungetc()'s byte first, then what the buffer holds read ahead */
    while ( stream->ungetidx != 0 && done < total )
    {
        *( char * )At = ( char )stream->ungetbuf[ --stream->ungetidx ];
        ++At;
        ++done;
    }

    n = stream->bufend - stream->bufidx;
    if ( n > total - done )
    {
        n = total - done;
    }
    if ( n != 0 )
    {
        CopyTo( At, stream->buffer + stream->bufidx, n );
        stream->bufidx += n;
        At += n;
        done += n;
    }

    /* The rest straight from the file, its pieces in a bank each, to the end
       of the file or an error */
    while ( done < total )
    {
        stream->bufidx = stream->bufend = 0;
        rc = _oocc_readl( stream->handle, ( char * )At, InBank( At, total - done ) );
        if ( rc <= 0 )
        {
            /* errno is set by the system layer */
            stream->status |= ( rc < 0 ) ? _OOCLIB_ERRORFLAG : _OOCLIB_EOFFLAG;
            break;
        }
        stream->pos.offset += rc;
        At += rc;
        done += ( _OOCLIB_size_t )rc;
    }

    return done;
}

_OOCLIB_size_t _OOCLIB_writelarge( struct _OOCLIB_file_t * stream, const char * src, _OOCLIB_size_t total )
{
    unsigned long At = ( unsigned long )src;
    _OOCLIB_size_t done = 0;
    unsigned piece;
    long rc;

    /* What the buffer holds is written first (by the caller) */
    while ( done < total )
    {
        piece = InBank( At, total - done );
        rc = _oocc_writel( stream->handle, ( const char * )At, piece );
        if ( rc > 0 )
        {
            stream->pos.offset += rc;
            At += rc;
            done += ( _OOCLIB_size_t )rc;
        }
        if ( rc != ( long )piece )
        {
            /* An error, or a short count (the volume full): errno is set by
               the system layer */
            stream->status |= _OOCLIB_ERRORFLAG;
            break;
        }
    }

    return done;
}

#endif

#ifdef TEST

#include "_OOCLIB_test.h"

int main( void )
{
    /* Tested by fread()'s driver and test/oodos/files.c */
    return TEST_RESULTS;
}

#endif

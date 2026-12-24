/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: <sys/stat.h>, an entry's kind, size and times. stat() is built for
** OODOS 2.x (oodos.lib; libsrc/oodos/stat.c says what each field holds), not
** for run816 or the OO-2's monitor. mode_t is a byte (sys/types.h), so the
** mode's bits are oocc's own: the kind, and the one user's rights.
*/

#ifndef _SYS_STAT_H
#define _SYS_STAT_H

#include <sys/types.h>
#include <time.h>

#define S_IXUSR         0x01
#define S_IWUSR         0x02
#define S_IRUSR         0x04
#define S_IRWXU         0x07
#define S_IEXEC         S_IXUSR
#define S_IWRITE        S_IWUSR
#define S_IREAD         S_IRUSR
#define S_IFDIR         0x10
#define S_IFREG         0x20
#define S_IFMT          0x30
#define S_ISDIR(m)      (((m) & S_IFMT) == S_IFDIR)
#define S_ISREG(m)      (((m) & S_IFMT) == S_IFREG)

struct stat {
    dev_t           st_dev;     /* 0 */
    ino_t           st_ino;     /* the entry's ID on its volume */
    mode_t          st_mode;
    nlink_t         st_nlink;   /* 1 */
    uid_t           st_uid;     /* 0 */
    gid_t           st_gid;     /* 0 */
    off_t           st_size;    /* a file's bytes; 0 for a folder */
    time_t          st_atime;   /* accessed */
    time_t          st_mtime;   /* modified */
    time_t          st_ctime;   /* created: OODOS keeps no status-change time */
};

int stat (const char* path, struct stat* buf);
/* path's entry into buf: 0, or -1 and errno */

int mkdir (const char* name, ...);              /* May take a mode argument */
/* oocc: as <unistd.h> declares it (OODOS 2.x; the mode is not used) */

#endif

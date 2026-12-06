/*
** oocc C6(a): OODOS 2.x's system call from C, for programs built with
** cl65 -t oodos (plans/c6-oodos-programs.md). The C library's own system
** layer (libsrc/native816/oodos) uses it; a program may too, for what C's
** library doesn't give. The functions, their blocks and their errors are the
** OODOS 2.x Programmer's Guide's (chapter 1, the system call; chapter 3, the
** function reference): this header names the ones oocc's library uses.
*/

#ifndef _OODOS_H
#define _OODOS_H

/* One OS_CALL ($00F800): fn in X, arg in A (its low 16 bits) and Y (its bank,
** for a pointer). The result is 0 when OODOS says done (carry clear), else
** OODOS's error (the E_ codes below); either way oodos_a and oodos_x hold A
** and X as OODOS left them (X is a 32-bit result's high word, else not kept).
** oodos_callp is the same call with a pointer.
*/
unsigned oodos_call (unsigned fn, unsigned long arg);
unsigned oodos_callp (unsigned fn, const void* arg);
extern unsigned oodos_a;
extern unsigned oodos_x;

/* The functions (chapter 1's table) */
#define OS_EXIT         0x0001
#define OS_TIME_GET     0x0002
#define CON_OUT         0x0100
#define CON_IN          0x0101
#define CON_STATUS      0x0102
#define CON_WRITE       0x0103
#define MEM_ALLOC       0x0200
#define MEM_FREE        0x0201
#define MEM_INFO        0x0202
#define FS_MOUNT        0x0300
#define FS_SYNC         0x0303
#define FS_OPEN         0x0304
#define FS_CLOSE        0x0305
#define FS_READ         0x0306
#define FS_WRITE        0x0307
#define FS_SEEK         0x0308
#define FS_TRUNCATE     0x0309
#define FS_DELETE       0x030E
#define FS_RENAME       0x030F
#define FS_CHDIR        0x0310
#define PROC_RUN        0x0400
#define PROC_ARGS       0x0401
#define PROC_SELF       0x0402
#define PROC_CWD        0x0403
#define TM_MS           0x1302

/* The errors (chapter 1) */
#define E_NOFUNC        0x0001
#define E_BADARG        0x0002
#define E_NOMEM         0x0003
#define E_NOTFOUND      0x0004
#define E_FULL          0x0005
#define E_BUSY          0x0006
#define E_BREAK         0x0007
#define E_FAULT         0x0008
#define E_IO            0x0009
#define E_NOMEDIA       0x000A
#define E_WPROT         0x000B
#define E_CHANGED       0x000C
#define E_EXISTS        0x000D
#define E_NOTEMPTY      0x000E
#define E_NOTDIR        0x000F
#define E_ISDIR         0x0010
#define E_BADNAME       0x0011
#define E_NOSPACE       0x0012
#define E_BADFS         0x0013
#define E_DAMAGED       0x0014
#define E_NOTIME        0x0015
#define E_BADPROG       0x0016
#define E_UNSUPP        0x0017
#define E_NODEV         0x0018
#define E_APERTURE      0x0019

/* MEM_ALLOC's block, and its flags */
struct oodos_mem_alloc {
    unsigned            len;            /* MAB_LEN: 8 */
    unsigned            flags;          /* MAB_FLAGS */
    unsigned            pages;          /* MAB_PAGES */
    unsigned            bank;           /* MAB_BANK, with MAF_INBANK */
};
#define MAF_CROSS       0x0001
#define MAF_BANK        0x0002
#define MAF_INBANK      0x0004

/* MEM_INFO's block: every figure in pages */
struct oodos_mem_info {
    unsigned            len;            /* MIB_LEN: 18 */
    unsigned            total;
    unsigned            free;
    unsigned            largest;
    unsigned            largest1;       /* the longest free run within one bank */
    unsigned            held;           /* the caller's segments and blocks */
    unsigned            blocks;         /* its blocks from MEM_ALLOC */
    unsigned            bpages;         /* their pages */
    unsigned            pool;           /* bank 0's pages it holds */
};

/* OS_TIME_GET's block */
struct oodos_time {
    unsigned            len;            /* TMB_LEN: 12 */
    unsigned            year;
    unsigned char       month, day, hour, minute, second, weekday;
    unsigned            ms;
};

/* FS_OPEN's block, and its modes */
struct oodos_fs_open {
    unsigned            len;            /* OPB_LEN: 8 */
    unsigned            mode;
    const char*         path;           /* 4 bytes, the 24-bit address and a 0 */
};
#define FSO_READ        0x0001
#define FSO_WRITE       0x0002
#define FSO_CREATE      0x0004
#define FSO_TRUNC       0x0008
#define FSO_EXCL        0x0010
#define FSO_APPEND      0x0020

/* FS_READ's and FS_WRITE's block */
struct oodos_fs_rw {
    unsigned            len;            /* RWB_LEN: 12 */
    unsigned            handle;
    void*               buf;            /* within one bank */
    unsigned            count;
    unsigned            done;
};

/* FS_SEEK's block */
struct oodos_fs_seek {
    unsigned            len;            /* SKB_LEN: 10 */
    unsigned            handle;
    long                offset;
    unsigned            whence;         /* FSS_SET, FSS_CUR, FSS_END */
};
#define FSS_SET         0
#define FSS_CUR         1
#define FSS_END         2

/* FS_RENAME's block */
struct oodos_fs_rename {
    unsigned            len;            /* RNB_LEN: 12 */
    unsigned            reserved;
    const char*         from;
    const char*         to;
};

/* FS_MOUNT's block (interface 2's), and its flags */
struct oodos_fs_mount {
    unsigned            len;            /* MTB_LEN: 18 */
    unsigned            flags;
    const char*         path;           /* the image file on the card's FAT volume */
    const char*         name;           /* the name to mount it as, or 0 */
    unsigned            user;
    const char*         format;
};
#define FSM_RDONLY      0x0001
#define FSM_CARD        0x0002
#define FSM_CPM         0x0004

/* PROC_RUN's block; X after it says how the program ended */
struct oodos_proc_run {
    unsigned            len;            /* PRB_LEN: 12 */
    unsigned            flags;          /* 0 */
    const char*         path;
    const char*         args;           /* its command line, or 0 */
};
#define PW_EXIT         0
#define PW_BREAK        1
#define PW_FAULT        2

/* PROC_CWD's block */
struct oodos_proc_cwd {
    unsigned            len;            /* CWB_LEN: 8 */
    unsigned            cap;            /* the buffer's room, its 0 included */
    char*               buf;            /* within one bank */
};

/* The process ID OODOS started the program with (crt0) */
extern unsigned oodos_pid;

#endif

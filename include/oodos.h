/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc C6(a): OODOS 2.x's system call from C, for programs built with
** cl65 -t oodos (plans/c6-oodos-programs.md). The C library's own system
** layer (libsrc/oodos) uses it; a program may too, for what C's
** library doesn't give. The functions, their blocks and their errors are the
** OODOS 2.x Programmer's Guide's (chapter 1, the system call; chapter 3, the
** function reference): this header names the ones oocc's library uses.
*/

#ifndef _OODOS_H
#define _OODOS_H

/* One OS_CALL ($00F800): fn in X, arg in A (its low 16 bits) and Y (its bank,
** for a pointer). The result is 0 when OODOS says done (carry clear), else
** OODOS's error (the E_ codes below); either way oodos_a and oodos_x give A
** and X as OODOS left them (X is a 32-bit result's high word, else not kept).
** oodos_callp is the same call with a pointer.
**
** oocc#254: the results are each thread's, kept in its direct page
** (spec/abi-65816.md section 5: $2A and $2C), and oodos_a and oodos_x read the
** calling thread's by __oodos_a() and __oodos_x(). The words _oodos_a and
** _oodos_x that objects built before this read by symbol are still written,
** by the main thread's calls only: such an object may be called from the main
** thread only.
*/
unsigned oodos_call (unsigned fn, unsigned long arg);
unsigned oodos_callp (unsigned fn, const void* arg);
unsigned __oodos_a (void);
unsigned __oodos_x (void);
#define oodos_a (__oodos_a ())
#define oodos_x (__oodos_x ())

/* The functions (chapter 1's table) */
#define OS_EXIT         0x0001u
#define OS_TIME_GET     0x0002u
#define CON_OUT         0x0100u
#define CON_IN          0x0101u
#define CON_STATUS      0x0102u
#define CON_WRITE       0x0103u
#define MEM_ALLOC       0x0200u
#define MEM_FREE        0x0201u
#define MEM_INFO        0x0202u
#define FS_MOUNT        0x0300u
#define FS_SYNC         0x0303u
#define FS_OPEN         0x0304u
#define FS_CLOSE        0x0305u
#define FS_READ         0x0306u
#define FS_WRITE        0x0307u
#define FS_SEEK         0x0308u
#define FS_TRUNCATE     0x0309u
#define FS_MKDIR        0x030Du
#define FS_DELETE       0x030Eu
#define FS_RENAME       0x030Fu
#define FS_CHDIR        0x0310u
#define PROC_RUN        0x0400u
#define PROC_ARGS       0x0401u
#define PROC_SELF       0x0402u
#define PROC_CWD        0x0403u
#define FS_VOLINFO      0x0302u
#define FS_INFO         0x030Au
#define FS_SETINFO      0x030Bu
#define PROC_STDIO      0x040Du         /* OODOS 2.3 */
#define PROC_PATH       0x040Fu         /* OODOS 2.14 (group $04's interface 4) */
#define PROC_ENVGET     0x0410u         /* OODOS 2.14 */
#define PROC_ENVSET     0x0411u         /* OODOS 2.14 */
#define PROC_ENVLIST    0x0412u         /* OODOS 2.14 */
#define TH_START        0x0413u         /* OODOS 2.17 (group $04's interface 5): oocc#254 */
#define TH_EXIT         0x0414u         /* OODOS 2.17 */
#define TH_JOIN         0x0415u         /* OODOS 2.17 */
#define TH_SELF         0x0416u         /* OODOS 2.17 */
#define TH_WAIT         0x0417u         /* OODOS 2.17 */
#define TH_WAKE         0x0418u         /* OODOS 2.17 */
#define PROC_YIELD      0x0408u
#define TM_SLEEP        0x1304u
#define TM_MS           0x1302u

/* The errors (chapter 1) */
#define E_NOFUNC        0x0001u
#define E_BADARG        0x0002u
#define E_NOMEM         0x0003u
#define E_NOTFOUND      0x0004u
#define E_FULL          0x0005u
#define E_BUSY          0x0006u
#define E_BREAK         0x0007u
#define E_FAULT         0x0008u
#define E_IO            0x0009u
#define E_NOMEDIA       0x000Au
#define E_WPROT         0x000Bu
#define E_CHANGED       0x000Cu
#define E_EXISTS        0x000Du
#define E_NOTEMPTY      0x000Eu
#define E_NOTDIR        0x000Fu
#define E_ISDIR         0x0010u
#define E_BADNAME       0x0011u
#define E_NOSPACE       0x0012u
#define E_BADFS         0x0013u
#define E_DAMAGED       0x0014u
#define E_NOTIME        0x0015u
#define E_BADPROG       0x0016u
#define E_UNSUPP        0x0017u
#define E_NODEV         0x0018u
#define E_APERTURE      0x0019u
#define E_NOJOB         0x001Bu         /* (OODOS 2.18) the OO-AP's: a poll with no job to poll */

/* MEM_ALLOC's block, and its flags */
struct oodos_mem_alloc {
    unsigned            len;            /* MAB_LEN: 8 */
    unsigned            flags;          /* MAB_FLAGS */
    unsigned            pages;          /* MAB_PAGES */
    unsigned            bank;           /* MAB_BANK, with MAF_INBANK */
};
#define MAF_CROSS       0x0001u
#define MAF_BANK        0x0002u
#define MAF_INBANK      0x0004u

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
#define FSO_READ        0x0001u
#define FSO_WRITE       0x0002u
#define FSO_CREATE      0x0004u
#define FSO_TRUNC       0x0008u
#define FSO_EXCL        0x0010u
#define FSO_APPEND      0x0020u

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
#define FSS_SET         0x0000u
#define FSS_CUR         0x0001u
#define FSS_END         0x0002u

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
#define FSM_RDONLY      0x0001u
#define FSM_CARD        0x0002u
#define FSM_CPM         0x0004u

/* PROC_RUN's block; X after it says how the program ended */
struct oodos_proc_run {
    unsigned            len;            /* PRB_LEN: 12 */
    unsigned            flags;          /* 0 */
    const char*         path;
    const char*         args;           /* its command line, or 0 */
};
#define PW_EXIT         0x0000u
#define PW_BREAK        0x0001u
#define PW_FAULT        0x0002u

/* PROC_CWD's block */
struct oodos_proc_cwd {
    unsigned            len;            /* CWB_LEN: 8 */
    unsigned            cap;            /* the buffer's room, its 0 included */
    char*               buf;            /* within one bank */
};

/* FS_INFO's and FS_SETINFO's block, as far as the name: OODOS fills as much as
** len says (FIB_LEN, 12 at least). The name's 256 bytes (FIB_NAME) follow it
** in a block of 350; oocc's library asks for none.
*/
struct oodos_fs_info {
    unsigned            len;            /* FIB_LEN: in the room, out the bytes filled */
    unsigned            handle;         /* in: a handle, when path is 0 */
    const char*         path;           /* in: a path, or 0 */
    unsigned            which;          /* in: FS_SETINFO's FSW_ fields */
    unsigned            reserved;       /* 0 */
    unsigned long       id;             /* the entry's ID on its volume */
    unsigned long       parent;         /* its folder's */
    unsigned            kind;           /* FSK_ */
    unsigned            flags;          /* FSF_ */
    char                type[4];
    char                creator[4];
    unsigned long       created;        /* FAT's packed date (high) and time; 0 none */
    unsigned long       modified;
    unsigned long       accessed;
    unsigned long       length;         /* a file's bytes */
    unsigned long       attrlen;
    unsigned long       entries;        /* a folder's */
    unsigned long       change;
    unsigned char       finder[32];
    unsigned            namelen;
};
#define FSK_FOLDER      0x0001u
#define FSK_FILE        0x0002u
#define FSF_LOCKED      0x0001u
#define FSF_HIDDEN      0x0002u
#define FSF_SYSTEM      0x0004u
#define FSF_BUNDLE      0x0008u
#define FSW_FLAGS       0x0001u
#define FSW_CREATED     0x0002u
#define FSW_MODIFIED    0x0004u
#define FSW_ACCESSED    0x0008u

/* FS_VOLINFO's block, as far as the name it is mounted as */
struct oodos_fs_volinfo {
    unsigned            len;            /* VIB_LEN: in the room, out the bytes filled */
    unsigned            index;          /* in: the nth volume mounted, from 0 */
    unsigned            flags;          /* FSV_ */
    unsigned            unit;
    unsigned long       blocks;
    unsigned long       free;
    unsigned long       blksize;
    unsigned long       files;
    unsigned long       folders;
    unsigned long       change;
    char                name[32];
};
#define FSV_RDONLY      0x0001u

/* PROC_STDIO's block (OODOS 2.3): the streams as they were */
struct oodos_proc_stdio {
    unsigned            len;            /* SIB_LEN: 10 */
    unsigned            flags;          /* SIF_: the streams to set; 0 none */
    unsigned            in;             /* a handle, or PROC_CONSOLE */
    unsigned            out;
    unsigned            err;
};
#define SIF_IN          0x0001u
#define SIF_OUT         0x0002u
#define SIF_ERR         0x0004u
#define PROC_CONSOLE    0xFFFFu

/* PROC_PATH's block (OODOS 2.14): a process's program file as a full path,
** NAME:/a/b/PROG.816 (a bundle's COMMAND.816's); A its length. 512 bytes of
** buffer always hold it. On an OODOS before 2.14, E_NOFUNC.
*/
struct oodos_proc_path {
    unsigned            len;            /* PPB_LEN: 10 */
    unsigned            cap;            /* the buffer's room, its 0 included */
    char*               buf;            /* within one bank */
    unsigned            id;             /* the process; 0 the caller */
};

/* PROC_ENVGET's and PROC_ENVSET's block (OODOS 2.14). PROC_ENVLIST takes
** PROC_CWD's (struct oodos_proc_cwd): each variable as NAME=VALUE and a 0, in
** the order they were first set, then a final 0; A their length, the final 0
** not counted. A name is letters, digits and '_', not starting with a digit,
** compared without case.
*/
struct oodos_proc_env {
    unsigned            len;            /* EVB_LEN: 12 */
    unsigned            cap;            /* PROC_ENVGET's buffer's room, its 0 included; 0 for PROC_ENVSET */
    const char*         name;           /* 0-ended */
    char*               buf;            /* PROC_ENVGET's buffer; PROC_ENVSET's value, 0-ended, or 0 to remove it */
};
#define ENV_MAX         4096u           /* the whole environment's bytes, names, '=', values and 0s (may rise) */
#define ENV_NAME_MAX    31u             /* a name's characters (may rise) */
#define ENV_VALUE_MAX   511u            /* a value's characters (may rise) */

/* TH_START's block (OODOS 2.17, oocc#254): A the thread's ID. <threads.h>'s
** thrd_create is the C library's way to start one.
*/
struct oodos_th_start {
    unsigned            len;            /* THB_LEN: 16 */
    unsigned            flags;          /* THF_ */
    unsigned long       entry;          /* the program's code, 24 bits: A and X its argument at its entry */
    void*               arg;
    unsigned            stack;          /* its stack's bytes: 0 for 1,024; 256 to 16,384 */
    unsigned            dp;             /* its direct page's bytes: 0 for 256; 64 to 256 */
};
#define TH_MAX          8u              /* a program's threads at most, the main one counted */
#define THF_DETACH      0x0001u
#define TJF_NOHANG      0x0001u         /* TH_JOIN's flags, in Y */
#define TJF_DETACH      0x0002u

/* TH_WAIT's block (OODOS 2.17): A how it ended (TWH_) */
struct oodos_th_wait {
    unsigned            len;            /* TWB_LEN: 12 */
    unsigned            flags;          /* TWF_ */
    volatile void*      addr;           /* 24 bits and a 0 */
    unsigned            value;          /* waits while it stays */
    unsigned            ms;             /* 0: no limit */
};
#define TWF_BYTE        0x0001u
#define TWH_WOKEN       0u
#define TWH_CHANGED     1u
#define TWH_TIME        2u

/* The process ID OODOS started the program with (crt0) */
extern unsigned oodos_pid;

#endif

/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C2: oodos's stage S1 trial (test/s1/main816.c) for oocc: the smoke test, then the OOFS trial on a block
 * device of RAM at RAMDISK_BASE, which the harness reads back and compares with the host's image. As oodos's,
 * but for how the RAM disk is reached: oocc's data pointers reach bank 0 only (spec/abi-65816.md section 2), so
 * each sector is copied between it and the caller's buffer by oo2_farcopy (s1.s), with long addresses.
 * Everything else, and the trial's other files, are oodos's, unchanged (plans/c2-oo2.md, answer 3).
 *
 * C4(d): in the large data model (__OOCC_LARGE__, spec/abi-65816.md section 9) a C pointer reaches any bank, so the
 * RAM disk is reached by pointers made from its 24-bit addresses and each sector copied by the library's memcpy
 * (MVN between any two banks, 9.7); oo2_farcopy isn't built. The small model's code is as it was. */
#include <stdint.h>
#ifdef __OOCC_LARGE__
#include <string.h>
#endif
#include "oofs.h"
#include "s1.h"

#define RAMDISK_BASE    0x100000UL      /* banks $10-$1F */
#define RAMDISK_SECTORS 2048UL          /* 1 MiB */

void smoke(void);
int trial(const struct oofs_dev *dev);

#ifndef __OOCC_LARGE__
/* s1.s: copy n bytes from the 24-bit address src to the 24-bit address dst (bank 0's are the C pointers' own) */
void oo2_farcopy(uint32_t dst, uint32_t src, unsigned n);
#endif

/* A sector never crosses a bank (each starts on a 512-byte boundary) */
static int rd_read(void *user, uint32_t lba, uint32_t count, void *buf)
{
    uint8_t *dst = buf;

    (void)user;
    if (lba > RAMDISK_SECTORS || count > RAMDISK_SECTORS - lba)
        return OOFS_EIO;
    while (count--) {
#ifdef __OOCC_LARGE__
        memcpy(dst, (const void *)(RAMDISK_BASE + lba * OOFS_SECTOR), OOFS_SECTOR);
#else
        oo2_farcopy((uintptr_t)dst, RAMDISK_BASE + lba * OOFS_SECTOR, OOFS_SECTOR);
#endif
        dst += OOFS_SECTOR;
        lba++;
    }
    return OOFS_OK;
}

static int rd_write(void *user, uint32_t lba, uint32_t count, const void *buf)
{
    const uint8_t *src = buf;

    (void)user;
    if (lba > RAMDISK_SECTORS || count > RAMDISK_SECTORS - lba)
        return OOFS_EIO;
    while (count--) {
#ifdef __OOCC_LARGE__
        memcpy((void *)(RAMDISK_BASE + lba * OOFS_SECTOR), src, OOFS_SECTOR);
#else
        oo2_farcopy(RAMDISK_BASE + lba * OOFS_SECTOR, (uintptr_t)src, OOFS_SECTOR);
#endif
        src += OOFS_SECTOR;
        lba++;
    }
    return OOFS_OK;
}

static int rd_barrier(void *user)
{
    (void)user;
    return OOFS_OK;
}

static struct oofs_dev ramdisk;

int main(void)
{
    int r;

    s1_mark(S1_MARK_START);
    s1_nl();
    s1_puts("S1 BEGIN");
    s1_nl();
    smoke();
    ramdisk.user = 0;
    ramdisk.read = rd_read;
    ramdisk.write = rd_write;
    ramdisk.barrier = rd_barrier;
    ramdisk.sectors = RAMDISK_SECTORS;
    r = trial(&ramdisk);
    s1_say("S1 END", r);
    s1_mark(S1_MARK_END);
    return r;
}

/*
 * Copyright (c) 2026 Nuvoton Technology Corp. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include <string.h>

#include "NuMicro.h"
#include "m3351_trng.h"

#define TRNG_HEALTH_MSK   (TRNG_STS_ESSUT_Msk | TRNG_STS_ESRCT_Msk | TRNG_STS_ESAPT_Msk)
#define TRNG_MODE_NRBG    (1UL << TRNG_CTL_MODE_Pos)
#define TRNG_BLOCK_WORDS  4U
#define TRNG_BLOCK_BYTES  (TRNG_BLOCK_WORDS * 4U)

static int32_t trng_wait_ready(void)
{
    uint32_t timeout = SystemCoreClock;

    while ((TRNG->STS & TRNG_STS_TRNGRDY_Msk) == 0UL) {
        if (timeout-- == 0UL) {
            return -1;
        }
    }
    return 0;
}

static int32_t trng_read_block(uint32_t blk[TRNG_BLOCK_WORDS])
{
    uint32_t timeout = SystemCoreClock;
    uint32_t sts;
    uint32_t i;

    TRNG->CTL |= TRNG_CTL_START_Msk;
    __DSB();

    do {
        sts = TRNG->STS;
        if ((sts & TRNG_STS_ERRIF_Msk) != 0UL) {
            return -1;
        }
        if (timeout-- == 0UL) {
            return -1;
        }
    } while ((sts & TRNG_STS_DVIF_Msk) == 0UL);

    for (i = 0U; i < TRNG_BLOCK_WORDS; i++) {
        blk[i] = TRNG->DATA_OUT[i];
    }

    /* Discard the block if any entropy-source health test is not passing */
    if ((TRNG->STS & (TRNG_HEALTH_MSK | TRNG_STS_ERRIF_Msk)) != TRNG_HEALTH_MSK) {
        return -1;
    }
    return 0;
}

int32_t m3351_trng_read(uint8_t *out, size_t len)
{
    uint32_t blk[TRNG_BLOCK_WORDS];
    size_t done = 0U;
    size_t n;
    int32_t ret = -1;
    uint32_t relock;

    if (out == NULL) {
        return -1;
    }

    /* TRNG_CTL is write-protected by SYS_REGLCTL: while locked, writes
     * (including START) are silently ignored and DVIF never sets.
     */
    relock = SYS_IsRegLocked();
    if (relock != 0UL) {
        SYS_UnlockReg();
    }

    if (trng_wait_ready() != 0) {
        goto exit;
    }

    TRNG->CTL = (TRNG->CTL & ~(TRNG_CTL_MODE_Msk | TRNG_CTL_DVIEN_Msk | TRNG_CTL_ERRIEN_Msk |
                               TRNG_CTL_KATEN_Msk)) |
                TRNG_CTL_TRNGEN_Msk | TRNG_MODE_NRBG;

    while (done < len) {
        if (trng_read_block(blk) != 0) {
            goto exit;
        }
        n = len - done;
        if (n > TRNG_BLOCK_BYTES) {
            n = TRNG_BLOCK_BYTES;
        }
        memcpy(&out[done], blk, n);
        done += n;
    }
    ret = 0;

exit:
    if (relock != 0UL) {
        SYS_LockReg();
    }
    memset(blk, 0, sizeof(blk));
    if (ret != 0) {
        memset(out, 0, len);
    }
    return ret;
}

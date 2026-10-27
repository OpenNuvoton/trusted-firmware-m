/*
 * Copyright (c) 2026 Nuvoton Technology Corp. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#ifndef __M3351_TRNG_H__
#define __M3351_TRNG_H__

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * \brief Read full-entropy bytes from the M3351 TRNG (NRBG output).
 *
 * The TRNG must have been enabled by RNG_Open() (done in
 * tfm_hal_platform_init()). Every 128-bit block is accepted only when the
 * hardware entropy-source health tests (start-up, repetition count and
 * adaptive proportion) report pass and no TRNG error is flagged.
 *
 * \return 0 on success, -1 on any TRNG or health-test failure. On failure
 *         the output buffer is cleared.
 */
int32_t m3351_trng_read(uint8_t *out, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* __M3351_TRNG_H__ */

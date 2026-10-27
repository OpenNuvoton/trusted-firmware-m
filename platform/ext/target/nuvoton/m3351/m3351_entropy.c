/*
 * Copyright (c) 2026 Nuvoton Technology Corp. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include "mbedtls/platform.h"
#include "psa/crypto.h"
#include "m3351_trng.h"

#if !defined(MBEDTLS_PSA_DRIVER_GET_ENTROPY)
#error "M3351: MBEDTLS_PSA_DRIVER_GET_ENTROPY must be enabled to use the TRNG entropy source"
#endif

/* True entropy source of the TF-PSA-Crypto entropy module that seeds and
 * reseeds CTR_DRBG.
 */
int mbedtls_platform_get_entropy(psa_driver_get_entropy_flags_t flags,
                                 size_t *estimate_bits,
                                 unsigned char *output, size_t output_size)
{
    if (flags != PSA_DRIVER_GET_ENTROPY_FLAGS_NONE) {
        return PSA_ERROR_NOT_SUPPORTED;
    }
    if ((estimate_bits == NULL) || (output == NULL)) {
        return PSA_ERROR_INVALID_ARGUMENT;
    }

    *estimate_bits = 0U;
    if (m3351_trng_read(output, output_size) != 0) {
        return PSA_ERROR_INSUFFICIENT_ENTROPY;
    }
    *estimate_bits = 8U * output_size;

    return 0;
}

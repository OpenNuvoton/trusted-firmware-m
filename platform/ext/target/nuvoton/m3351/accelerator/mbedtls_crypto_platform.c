/*
 * SPDX-FileCopyrightText: Copyright (c) 2026 Nuvoton Technology Corporation
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdint.h>
#include <stdbool.h>
#include "psa/crypto.h"
#include "NuMicro.h"

#ifdef MBEDTLS_PSA_CRYPTO_EXTERNAL_RNG
/*
 * Override the __weak stub in bl2/src/psa_stub_rng.c.
 * This strong definition will be preferred by the linker.
 */
psa_status_t mbedtls_psa_external_get_random(
    mbedtls_psa_external_random_context_t *context,
    uint8_t *output, size_t output_size, size_t *output_length)
{
    static bool _initialized = false;
    int32_t bytes_generated;

    (void)context;

    /* Unlock protected registers */
    SYS_UnlockReg();

    /* NOTE: For RNG to work, both CRYPTO and TRNG must configure as Secure. */
    if (!_initialized) {
        /* Enable CRYPTO module clock */
        CLK_EnableModuleClock(CRPT_MODULE);

        /* Enable TRNG module clock */
        CLK_EnableModuleClock(TRNG_MODULE);

	if (RNG_Open() < 0) {
	    return PSA_ERROR_HARDWARE_FAILURE;
	}

	_initialized = true;
    }

    bytes_generated = RNG_EntropyPoll(output, output_size);
    if (bytes_generated < 0) {
        return PSA_ERROR_HARDWARE_FAILURE;
    }

    if (output_length) {
        *output_length = bytes_generated;
    }

    return PSA_SUCCESS;
}
#endif /* MBEDTLS_PSA_CRYPTO_EXTERNAL_RNG */

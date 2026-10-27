/*
 * Copyright (c) 2024-2025 Nuvoton Technology Corp. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#ifndef TF_PSA_CRYPTO_EXTRA_CONFIG_H
#define TF_PSA_CRYPTO_EXTRA_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

/* Enable M3351 Hardware Crypto Driver in PSA Crypto Core */
#define PSA_CRYPTO_DRIVER_M3351 1

/* Acceleration capabilities */
#define MBEDTLS_PSA_ACCEL_ALG_SHA_256
#define MBEDTLS_PSA_ACCEL_ALG_SHA_224

#define MBEDTLS_PSA_ACCEL_KEY_TYPE_AES
#define MBEDTLS_PSA_ACCEL_ALG_ECB_NO_PADDING
#define MBEDTLS_PSA_ACCEL_ALG_CBC_NO_PADDING
#define MBEDTLS_PSA_ACCEL_ALG_CBC_PKCS7
#define MBEDTLS_PSA_ACCEL_ALG_CTR

/* Hardware TRNG (m3351_entropy.c) as the true entropy source of the
 * CTR_DRBG, in addition to the NV seed. Enabled by the M3351_TRNG_ENTROPY
 * platform option. BL2 shares this file but uses
 * MBEDTLS_PSA_CRYPTO_EXTERNAL_RNG, which excludes an entropy source.
 */
#if defined(M3351_TRNG_ENTROPY) && !defined(MBEDTLS_PSA_CRYPTO_EXTERNAL_RNG)
#define MBEDTLS_PSA_DRIVER_GET_ENTROPY
#undef MBEDTLS_ENTROPY_NO_SOURCES_OK
#endif

#ifdef __cplusplus
}
#endif

#endif /* TF_PSA_CRYPTO_EXTRA_CONFIG_H */

/*
 * Copyright (c) 2026, Nuvoton Technology Corp. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

/*
 * Crypto primitives for MCUboot encrypted images on M3351 (MCUboot uses the
 * PSA Crypto API through the thin PSA Crypto core, which offers neither ECDH
 * nor HKDF and holds a single key slot):
 *  - AES-CTR (bootutil/crypto/aes_ctr_psa.h) on the CRYPTO AES engine. The
 *    image key stays in a local context, so the signature verification key
 *    imported into the thin core slot cannot evict it.
 *  - ECIES-P256 decryption of the image AES key (boot_decrypt_key()): ECDH
 *    with p256-m, HKDF-SHA256 and HMAC-SHA256 on psa_hash_*(), AES-128-CTR,
 *    following MCUboot's "MCUBoot_ECIES_v1" scheme (imgtool -E).
 */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "mcuboot_config/mcuboot_config.h"

#if defined(MCUBOOT_ENC_IMAGES)

#include "psa/crypto.h"
#include "m3351_crypto_native.h"

#include "bootutil/crypto/aes_ctr.h"
#include "bootutil/enc_key.h"
#include "bootutil/sign_key.h"
#include "bootutil/bootutil_log.h"

BOOT_LOG_MODULE_DECLARE(mcuboot);

#if defined(MCUBOOT_ENCRYPT_EC256)
#include "p256-m/p256-m.h"
#endif

#define ENC_AES_BLOCK_SIZE 16

/* One context per image slot of every image, plus one spare */
#define ENC_AES_CTX_NUM (MCUBOOT_IMAGE_NUMBER * 2 + 1)

static m3351_native_aes_ctx_t enc_aes_ctx[ENC_AES_CTX_NUM];
static uint8_t enc_aes_ctx_used[ENC_AES_CTX_NUM];

static void secure_zero(void *buf, size_t len)
{
    volatile uint8_t *p = buf;

    while (len--) {
        *p++ = 0;
    }
}

/* The key stream for the first block starts at byte blk_off of E(counter) */
static int aes_ctr_crypt(m3351_native_aes_ctx_t *aes, uint8_t *counter,
                         const uint8_t *in, uint32_t len, size_t blk_off,
                         uint8_t *out)
{
    uint8_t stream[ENC_AES_BLOCK_SIZE];
    size_t n = blk_off;
    int i;

    if (aes == NULL || blk_off >= ENC_AES_BLOCK_SIZE) {
        return -1;
    }

    while (len > 0) {
        if (m3351_native_aes_crypt_ecb(aes, 1, counter, stream) != M3351_CRYPTO_SUCCESS) {
            secure_zero(stream, sizeof(stream));
            return -1;
        }
        for (i = ENC_AES_BLOCK_SIZE - 1; i >= 0; i--) {
            if (++counter[i] != 0) {
                break;
            }
        }
        for (; n < ENC_AES_BLOCK_SIZE && len > 0; n++, len--) {
            *out++ = *in++ ^ stream[n];
        }
        n = 0;
    }

    secure_zero(stream, sizeof(stream));
    return 0;
}

static m3351_native_aes_ctx_t *ctx_from_id(psa_key_id_t key)
{
    if (key == PSA_KEY_ID_NULL || key > ENC_AES_CTX_NUM ||
        !enc_aes_ctx_used[key - 1]) {
        return NULL;
    }
    return &enc_aes_ctx[key - 1];
}

void bootutil_aes_ctr_init(bootutil_aes_ctr_context *ctx)
{
    ctx->key = PSA_KEY_ID_NULL;
}

void bootutil_aes_ctr_drop(bootutil_aes_ctr_context *ctx)
{
    m3351_native_aes_ctx_t *aes = ctx_from_id(ctx->key);

    if (aes != NULL) {
        secure_zero(aes, sizeof(*aes));
        enc_aes_ctx_used[ctx->key - 1] = 0;
    }
    ctx->key = PSA_KEY_ID_NULL;
}

int bootutil_aes_ctr_set_key(bootutil_aes_ctr_context *ctx, const uint8_t *k)
{
    size_t i;

    bootutil_aes_ctr_drop(ctx);

    for (i = 0; i < ENC_AES_CTX_NUM; i++) {
        if (!enc_aes_ctx_used[i]) {
            break;
        }
    }
    if (i == ENC_AES_CTX_NUM) {
        return -1;
    }

    if (m3351_native_aes_setkey(&enc_aes_ctx[i], k, BOOT_ENC_KEY_SIZE * 8) !=
        M3351_CRYPTO_SUCCESS) {
        secure_zero(&enc_aes_ctx[i], sizeof(enc_aes_ctx[i]));
        return -1;
    }

    enc_aes_ctx_used[i] = 1;
    ctx->key = (psa_key_id_t)(i + 1);
    return 0;
}

int bootutil_aes_ctr_encrypt(bootutil_aes_ctr_context *ctx, uint8_t *counter,
                             const uint8_t *m, uint32_t mlen, size_t blk_off,
                             uint8_t *c)
{
    return aes_ctr_crypt(ctx_from_id(ctx->key), counter, m, mlen, blk_off, c);
}

int bootutil_aes_ctr_decrypt(bootutil_aes_ctr_context *ctx, uint8_t *counter,
                             const uint8_t *c, uint32_t clen, size_t blk_off,
                             uint8_t *m)
{
    return aes_ctr_crypt(ctx_from_id(ctx->key), counter, c, clen, blk_off, m);
}

#if defined(MCUBOOT_ENCRYPT_EC256)

#define SHA256_SIZE      32
#define SHA256_BLOCK     64
#define HKDF_INFO        "MCUBoot_ECIES_v1"
#define HKDF_INFO_LEN    (sizeof(HKDF_INFO) - 1)

extern const struct bootutil_key bootutil_enc_key;

static int hmac_sha256(const uint8_t *key, size_t key_len,
                       const uint8_t *d1, size_t d1_len,
                       const uint8_t *d2, size_t d2_len,
                       const uint8_t *d3, size_t d3_len,
                       uint8_t mac[SHA256_SIZE])
{
    psa_hash_operation_t op = PSA_HASH_OPERATION_INIT;
    uint8_t pad[SHA256_BLOCK];
    uint8_t inner[SHA256_SIZE];
    size_t len;
    size_t i;
    int rc = -1;

    if (key_len > SHA256_BLOCK) {
        return -1;
    }

    memset(pad, 0x36, sizeof(pad));
    for (i = 0; i < key_len; i++) {
        pad[i] ^= key[i];
    }
    if (psa_hash_setup(&op, PSA_ALG_SHA_256) != PSA_SUCCESS ||
        psa_hash_update(&op, pad, sizeof(pad)) != PSA_SUCCESS ||
        (d1_len && psa_hash_update(&op, d1, d1_len) != PSA_SUCCESS) ||
        (d2_len && psa_hash_update(&op, d2, d2_len) != PSA_SUCCESS) ||
        (d3_len && psa_hash_update(&op, d3, d3_len) != PSA_SUCCESS) ||
        psa_hash_finish(&op, inner, sizeof(inner), &len) != PSA_SUCCESS) {
        goto out;
    }

    for (i = 0; i < sizeof(pad); i++) {
        pad[i] ^= 0x36 ^ 0x5c;
    }
    if (psa_hash_setup(&op, PSA_ALG_SHA_256) != PSA_SUCCESS ||
        psa_hash_update(&op, pad, sizeof(pad)) != PSA_SUCCESS ||
        psa_hash_update(&op, inner, sizeof(inner)) != PSA_SUCCESS ||
        psa_hash_finish(&op, mac, SHA256_SIZE, &len) != PSA_SUCCESS) {
        goto out;
    }
    rc = 0;

out:
    if (rc != 0) {
        (void)psa_hash_abort(&op);
    }
    secure_zero(pad, sizeof(pad));
    secure_zero(inner, sizeof(inner));
    return rc;
}

/* RFC 5869 HKDF-SHA256 with an empty salt */
static int hkdf_sha256(const uint8_t *ikm, size_t ikm_len,
                       uint8_t *okm, size_t okm_len)
{
    static const uint8_t salt[SHA256_SIZE] = { 0 };
    uint8_t prk[SHA256_SIZE];
    uint8_t t[SHA256_SIZE];
    size_t t_len = 0;
    size_t chunk;
    uint8_t counter = 1;
    int rc = -1;

    if (hmac_sha256(salt, sizeof(salt), ikm, ikm_len, NULL, 0, NULL, 0, prk) != 0) {
        goto out;
    }

    while (okm_len > 0) {
        if (hmac_sha256(prk, sizeof(prk), t, t_len,
                        (const uint8_t *)HKDF_INFO, HKDF_INFO_LEN,
                        &counter, 1, t) != 0) {
            goto out;
        }
        t_len = sizeof(t);
        chunk = (okm_len < sizeof(t)) ? okm_len : sizeof(t);
        memcpy(okm, t, chunk);
        okm += chunk;
        okm_len -= chunk;
        counter++;
    }
    rc = 0;

out:
    secure_zero(prk, sizeof(prk));
    secure_zero(t, sizeof(t));
    return rc;
}

static int der_get(const uint8_t **p, const uint8_t *end, uint8_t tag,
                   size_t *len)
{
    size_t n;

    if (end - *p < 2 || **p != tag) {
        return -1;
    }
    (*p)++;
    n = *(*p)++;
    if (n & 0x80) {
        size_t bytes = n & 0x7f;

        if (bytes == 0 || bytes > 2 || (size_t)(end - *p) < bytes) {
            return -1;
        }
        n = 0;
        while (bytes--) {
            n = (n << 8) | *(*p)++;
        }
    }
    if ((size_t)(end - *p) < n) {
        return -1;
    }
    *len = n;
    return 0;
}

/*
 * Extracts the private scalar of the PKCS#8 (RFC 5208 / RFC 5915) P-256 key
 * produced by "imgtool getpriv": SEQ { INT 0, SEQ { OID, OID },
 * OCTET STRING { SEQ { INT 1, OCTET STRING priv, ... } } }
 */
static int parse_priv_enckey(const uint8_t *p, size_t key_len, uint8_t priv[32])
{
    static const uint8_t alg_id[] = {
        0x06, 0x07, 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x02, 0x01,       /* id-ecPublicKey */
        0x06, 0x08, 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x03, 0x01, 0x07  /* secp256r1 */
    };
    const uint8_t *end = p + key_len;
    size_t len;

    if (der_get(&p, end, 0x30, &len) != 0 ||
        der_get(&p, end, 0x02, &len) != 0 || len != 1 || p[0] != 0) {
        return -1;
    }
    p += len;
    if (der_get(&p, end, 0x30, &len) != 0 || len != sizeof(alg_id) ||
        memcmp(p, alg_id, sizeof(alg_id)) != 0) {
        return -1;
    }
    p += len;
    if (der_get(&p, end, 0x04, &len) != 0 ||
        der_get(&p, end, 0x30, &len) != 0 ||
        der_get(&p, end, 0x02, &len) != 0 || len != 1 || p[0] != 1) {
        return -1;
    }
    p += len;
    if (der_get(&p, end, 0x04, &len) != 0 || len != 32) {
        return -1;
    }
    memcpy(priv, p, 32);
    return 0;
}

/*
 * Decrypts the ENCEC256 TLV: ephemeral public key (65), HMAC-SHA256 tag (32)
 * and the AES-CTR encrypted image key.
 */
int boot_decrypt_key(const uint8_t *buf, uint8_t *enckey)
{
    uint8_t priv[EC_PRIVK_LEN];
    uint8_t shared[EC_SHARED_LEN];
    uint8_t derived[BOOT_ENC_KEY_SIZE + SHA256_SIZE];
    uint8_t tag[SHA256_SIZE];
    uint8_t counter[ENC_AES_BLOCK_SIZE];
    m3351_native_aes_ctx_t aes;
    uint8_t diff = 0;
    size_t i;
    int rc = -1;

    memset(&aes, 0, sizeof(aes));

    if (bootutil_enc_key.key == NULL || bootutil_enc_key.len == NULL ||
        parse_priv_enckey(bootutil_enc_key.key, *bootutil_enc_key.len, priv) != 0) {
        goto out;
    }

    if (buf[EC_PUBK_INDEX] != 0x04 ||
        p256_ecdh_shared_secret(shared, priv, &buf[EC_PUBK_INDEX + 1]) != P256_SUCCESS) {
        goto out;
    }

    if (hkdf_sha256(shared, sizeof(shared), derived, sizeof(derived)) != 0) {
        goto out;
    }

    if (hmac_sha256(&derived[BOOT_ENC_KEY_SIZE], SHA256_SIZE,
                    &buf[EC_CIPHERKEY_INDEX], EC_CIPHERKEY_LEN,
                    NULL, 0, NULL, 0, tag) != 0) {
        goto out;
    }
    for (i = 0; i < sizeof(tag); i++) {
        diff |= tag[i] ^ buf[EC_TAG_INDEX + i];
    }
    if (diff != 0) {
        goto out;
    }

    memset(counter, 0, sizeof(counter));
    if (m3351_native_aes_setkey(&aes, derived, BOOT_ENC_KEY_SIZE * 8) != M3351_CRYPTO_SUCCESS ||
        aes_ctr_crypt(&aes, counter, &buf[EC_CIPHERKEY_INDEX], BOOT_ENC_KEY_SIZE,
                      0, enckey) != 0) {
        goto out;
    }
    rc = 0;

out:
    if (rc != 0) {
        BOOT_LOG_ERR("Image encryption key decryption failed");
        secure_zero(enckey, BOOT_ENC_KEY_SIZE);
    }
    secure_zero(&aes, sizeof(aes));
    secure_zero(priv, sizeof(priv));
    secure_zero(shared, sizeof(shared));
    secure_zero(derived, sizeof(derived));
    secure_zero(tag, sizeof(tag));
    return rc;
}
#endif /* MCUBOOT_ENCRYPT_EC256 */

#endif /* MCUBOOT_ENC_IMAGES */

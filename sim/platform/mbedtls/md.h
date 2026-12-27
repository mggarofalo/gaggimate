// Host shim for mbedtls/md.h: one-shot HMAC-SHA256 over the SHA-256 in sha256.h (client pairing, RFC 2104).
// Also the host HMAC of the native suites (test/client_auth_common/vectors.h).
#pragma once

#include "sha256.h"
#include <stdlib.h>

typedef enum { MBEDTLS_MD_NONE = 0, MBEDTLS_MD_SHA256 = 6 } mbedtls_md_type_t;
typedef struct {
    mbedtls_md_type_t type;
} mbedtls_md_info_t;

static inline const mbedtls_md_info_t *mbedtls_md_info_from_type(mbedtls_md_type_t type) {
    static const mbedtls_md_info_t sha256 = {MBEDTLS_MD_SHA256};
    return type == MBEDTLS_MD_SHA256 ? &sha256 : NULL;
}

// SHA-256 only. Returns 0 on success, as mbedTLS does.
static inline int mbedtls_md_hmac(const mbedtls_md_info_t *info, const unsigned char *key, size_t keylen,
                                  const unsigned char *input, size_t ilen, unsigned char *output) {
    if (info == NULL || info->type != MBEDTLS_MD_SHA256)
        return -1;
    unsigned char block[64] = {0};
    if (keylen > sizeof(block))
        mbedtls_sha256_ret(key, keylen, block, 0);
    else
        memcpy(block, key, keylen);
    unsigned char *inner = (unsigned char *)malloc(sizeof(block) + ilen);
    if (inner == NULL)
        return -1;
    for (size_t i = 0; i < sizeof(block); i++)
        inner[i] = block[i] ^ 0x36;
    memcpy(inner + sizeof(block), input, ilen);
    unsigned char outer[sizeof(block) + 32];
    mbedtls_sha256_ret(inner, sizeof(block) + ilen, outer + sizeof(block), 0);
    free(inner);
    for (size_t i = 0; i < sizeof(block); i++)
        outer[i] = block[i] ^ 0x5c;
    return mbedtls_sha256_ret(outer, sizeof(outer), output, 0);
}

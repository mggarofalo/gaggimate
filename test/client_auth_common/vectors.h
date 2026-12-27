// Shared by the client pairing suites: the vector file and a host HMAC-SHA256.
#ifndef CLIENT_AUTH_TEST_VECTORS_H
#define CLIENT_AUTH_TEST_VECTORS_H

#include <ArduinoJson.h>
#include <fstream>
#include <sstream>
#include <string>
#include <unity.h>

#include "../../sim/platform/mbedtls/md.h"
#include "display/core/ClientAuth.h"

// RFC 2104 over a portable SHA-256; the firmware uses mbedTLS. The vectors were computed with Python's hmac, so
// this implementation is checked by them as well.
inline client_auth::Digest hostHmac(const uint8_t *key, size_t keyLen, const std::string &message) {
    client_auth::Digest digest{};
    mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), key, keyLen,
                    reinterpret_cast<const unsigned char *>(message.data()), message.size(), digest.data());
    return digest;
}

// test/client_auth_vectors.json, found beside this folder or from the project folder (where pio test runs).
inline JsonDocument &vectors() {
    static JsonDocument doc;
    static bool loaded = false;
    if (loaded)
        return doc;
    const std::string here = __FILE__;
    const std::string candidates[] = {here.substr(0, here.find_last_of('/')) + "/../client_auth_vectors.json",
                                      "test/client_auth_vectors.json"};
    for (const auto &path : candidates) {
        std::ifstream file(path);
        if (!file)
            continue;
        std::stringstream text;
        text << file.rdbuf();
        loaded = deserializeJson(doc, text.str()) == DeserializationError::Ok;
        break;
    }
    TEST_ASSERT_TRUE_MESSAGE(loaded, "could not read test/client_auth_vectors.json");
    return doc;
}

inline std::string text(JsonVariantConst value) { return value.as<std::string>(); }

#endif // CLIENT_AUTH_TEST_VECTORS_H

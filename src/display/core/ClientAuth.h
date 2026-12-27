#ifndef CLIENTAUTH_H
#define CLIENTAUTH_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

// Decides whether a request to the display's web server comes from a paired client: the request token,
// the string its MAC covers, which paths need one, the replay window, and the verdict for a request.
// The scheme is specified in openspec/specs/client-pairing/spec.md. STL only, with HMAC-SHA256 passed in,
// so it is unit-tested on the host (test/test_client_auth) against test/client_auth_vectors.json.
namespace client_auth {

constexpr int SCHEME_VERSION = 1; // "auth" in GET /api/auth and in the mDNS TXT record
constexpr int MAX_CLIENTS = 8;    // slots are numbered 1 to MAX_CLIENTS
constexpr size_t REPLAY_WINDOW = 16;
constexpr uint64_t MAX_COUNTER = (1ULL << 53) - 1; // exact in a JavaScript number
constexpr char TOKEN_HEADER[] = "X-GM-Auth";
constexpr char TOKEN_PARAM[] = "gm";

using Digest = std::array<uint8_t, 32>;
using Key = std::array<uint8_t, 32>;
// HMAC-SHA256(key, message).
using Hmac = std::function<Digest(const uint8_t *key, size_t keyLen, const std::string &message)>;

inline std::string toHex(const uint8_t *data, size_t len) {
    static const char digits[] = "0123456789abcdef";
    std::string hex;
    hex.reserve(len * 2);
    for (size_t i = 0; i < len; i++) {
        hex += digits[data[i] >> 4];
        hex += digits[data[i] & 0x0f];
    }
    return hex;
}

// Lower-case hex of exactly len bytes; anything else is refused.
inline bool fromHex(const std::string &hex, uint8_t *out, size_t len) {
    if (hex.size() != len * 2)
        return false;
    auto nibble = [](char c) -> int {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        return -1;
    };
    for (size_t i = 0; i < len; i++) {
        const int high = nibble(hex[i * 2]);
        const int low = nibble(hex[i * 2 + 1]);
        if (high < 0 || low < 0)
            return false;
        out[i] = static_cast<uint8_t>(high << 4 | low);
    }
    return true;
}

// Compares without stopping at the first difference, so the time taken says nothing about where it is.
inline bool constantTimeEquals(const std::string &a, const std::string &b) {
    if (a.size() != b.size())
        return false;
    unsigned char difference = 0;
    for (size_t i = 0; i < a.size(); i++)
        difference |= static_cast<unsigned char>(a[i] ^ b[i]);
    return difference == 0;
}

// A decimal number as the scheme writes them: digits only, no leading zero, between min and max.
inline bool parseDecimal(const std::string &text, uint64_t min, uint64_t max, uint64_t &value) {
    if (text.empty() || text.size() > 20 || (text.size() > 1 && text[0] == '0'))
        return false;
    uint64_t result = 0;
    for (const char c : text) {
        if (c < '0' || c > '9')
            return false;
        const uint64_t digit = static_cast<uint64_t>(c - '0');
        if (result > (UINT64_MAX - digit) / 10)
            return false;
        result = result * 10 + digit;
    }
    if (result < min || result > max)
        return false;
    value = result;
    return true;
}

struct Token {
    int cid = 0;
    uint64_t ctr = 0;
    std::string mac; // 64 lower-case hex characters
};

// "v1.<cid>.<ctr>.<mac>"
inline bool parseToken(const std::string &text, Token &token) {
    std::string parts[4];
    size_t part = 0;
    for (const char c : text) {
        if (c == '.') {
            if (++part == 4)
                return false;
        } else {
            parts[part] += c;
        }
    }
    uint64_t cid = 0;
    uint64_t ctr = 0;
    Digest mac;
    if (part != 3 || parts[0] != "v1" || !parseDecimal(parts[1], 1, MAX_CLIENTS, cid) ||
        !parseDecimal(parts[2], 1, MAX_COUNTER, ctr) || !fromHex(parts[3], mac.data(), mac.size()))
        return false;
    token.cid = static_cast<int>(cid);
    token.ctr = ctr;
    token.mac = parts[3];
    return true;
}

// What a request's MAC covers. boot: the per-boot value from /api/auth. method: upper case. path: percent-decoded,
// no query. The path is last so nothing after it can be mistaken for another field.
inline std::string canonicalRequest(const std::string &boot, int cid, uint64_t ctr, const std::string &method,
                                    const std::string &path) {
    return "gm1\n" + boot + "\n" + std::to_string(cid) + "\n" + std::to_string(ctr) + "\n" + method + "\n" + path;
}

inline std::string requestMac(const Key &key, const std::string &boot, int cid, uint64_t ctr, const std::string &method,
                              const std::string &path, const Hmac &hmac) {
    const Digest digest = hmac(key.data(), key.size(), canonicalRequest(boot, cid, ctr, method, path));
    return toHex(digest.data(), digest.size());
}

// The WebSocket and everything under /api/ need a token, except the two requests a client makes before it has a key.
// Every other path is the web UI's files or a captive-portal probe. Paths are compared as the server matches them:
// exactly, and with letter case.
inline bool isProtected(const std::string &path) {
    if (path == "/ws")
        return true;
    if (path == "/api/auth" || path == "/api/pair")
        return false;
    return path.rfind("/api/", 0) == 0;
}

// The highest counters accepted from one client. Zeros at boot and after pairing; kept in RAM only.
struct ReplayWindow {
    std::array<uint64_t, REPLAY_WINDOW> seen{};

    // True, and remembers ctr, when it was not seen before and is above the smallest counter kept.
    bool accept(uint64_t ctr) {
        size_t smallest = 0;
        for (size_t i = 0; i < seen.size(); i++) {
            if (seen[i] == ctr)
                return false;
            if (seen[i] < seen[smallest])
                smallest = i;
        }
        if (ctr <= seen[smallest])
            return false;
        seen[smallest] = ctr;
        return true;
    }
    void clear() { seen.fill(0); }
};

enum class Verdict {
    Exempt,   // setup access-point mode: nothing is checked
    Public,   // a path that needs no token
    Signed,   // a valid token
    Unsigned, // no token, and none is required yet
    Unpaired, // no token, and one is required
    Malformed,
    UnknownClient,
    BadMac,
    Replay,
};

inline bool isAllowed(Verdict verdict) { return verdict <= Verdict::Unsigned; }

// The body of the 401 answer.
inline const char *reason(Verdict verdict) {
    switch (verdict) {
    case Verdict::Unpaired:
        return "unpaired";
    case Verdict::Malformed:
        return "malformed";
    case Verdict::UnknownClient:
        return "unknown-client";
    case Verdict::BadMac:
        return "bad-mac";
    case Verdict::Replay:
        return "replay";
    default:
        return "";
    }
}

struct Request {
    std::string method; // upper case; GET for a WebSocket upgrade
    std::string path;   // percent-decoded, no query
    bool hasHeader = false;
    std::string header; // X-GM-Auth
    bool hasParam = false;
    std::string param; // ?gm=
};

struct Mode {
    bool required = false;    // the "require pairing" switch
    bool accessPoint = false; // setup access-point mode
};

// The key of the client in a slot, or nullptr when the slot is empty.
using KeyLookup = std::function<const Key *(int cid)>;

// The verdict for one request. A token that is presented is checked even when none is required, so a client can prove
// its signing before the switch is turned on. The counter is recorded only after the MAC has matched: a caller without
// the key cannot move a client's window.
inline Verdict check(const Request &request, const Mode &mode, const std::string &boot, const KeyLookup &keyOf,
                     std::array<ReplayWindow, MAX_CLIENTS> &windows, const Hmac &hmac) {
    if (mode.accessPoint)
        return Verdict::Exempt;
    if (!isProtected(request.path))
        return Verdict::Public;
    if (!request.hasHeader && !request.hasParam)
        return mode.required ? Verdict::Unpaired : Verdict::Unsigned;
    if (request.hasHeader && request.hasParam)
        return Verdict::Malformed;
    Token token;
    if (!parseToken(request.hasHeader ? request.header : request.param, token))
        return Verdict::Malformed;
    const Key *key = keyOf(token.cid);
    if (key == nullptr)
        return Verdict::UnknownClient;
    if (!constantTimeEquals(requestMac(*key, boot, token.cid, token.ctr, request.method, request.path, hmac), token.mac))
        return Verdict::BadMac;
    if (!windows[token.cid - 1].accept(token.ctr))
        return Verdict::Replay;
    return Verdict::Signed;
}

} // namespace client_auth

#endif // CLIENTAUTH_H

#ifndef PAIRINGCODE_H
#define PAIRINGCODE_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "ClientAuth.h"

// The one-time code a client is paired with: how it is written (base32, the typed form, the QR code's URL), what a
// client must send to prove it knows the code, the key both sides derive from it, and how long it lives.
// Specified in openspec/specs/client-pairing/spec.md. STL only; unit-tested on the host (test/test_pairing_code).
namespace pairing_code {

constexpr size_t CODE_BYTES = 16;
constexpr size_t CODE_CHARS = 26; // 16 bytes in base32 without padding
constexpr size_t NONCE_BYTES = 16;
constexpr size_t MAX_NAME_BYTES = 24;
constexpr uint64_t WINDOW_MS = 120000;
constexpr char ALPHABET[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567"; // RFC 4648

using Code = std::array<uint8_t, CODE_BYTES>;

// 26 upper-case characters.
inline std::string encode(const Code &code) {
    std::string text;
    text.reserve(CODE_CHARS);
    uint32_t buffer = 0;
    int bits = 0;
    for (const uint8_t byte : code) {
        buffer = buffer << 8 | byte;
        bits += 8;
        while (bits >= 5) {
            text += ALPHABET[buffer >> (bits - 5) & 0x1f];
            bits -= 5;
        }
    }
    if (bits > 0)
        text += ALPHABET[buffer << (5 - bits) & 0x1f];
    return text;
}

// Reads what a person typed: either letter case, with '-' and spaces anywhere. Refuses a wrong length, a character
// outside the alphabet, and a last character whose two spare bits are not zero (so every code has one spelling).
inline bool decode(const std::string &text, Code &code) {
    uint32_t buffer = 0;
    int bits = 0;
    size_t chars = 0;
    size_t bytes = 0;
    for (char c : text) {
        if (c == '-' || c == ' ')
            continue;
        if (c >= 'a' && c <= 'z')
            c = static_cast<char>(c - 'a' + 'A');
        int value = -1;
        if (c >= 'A' && c <= 'Z')
            value = c - 'A';
        else if (c >= '2' && c <= '7')
            value = c - '2' + 26;
        if (value < 0 || ++chars > CODE_CHARS)
            return false;
        buffer = buffer << 5 | static_cast<uint32_t>(value);
        bits += 5;
        if (bits >= 8) {
            code[bytes++] = static_cast<uint8_t>(buffer >> (bits - 8));
            bits -= 8;
        }
    }
    return chars == CODE_CHARS && (buffer & 0x03) == 0;
}

// "3-AAAQE-AYEAU-DAOCA-JBIFQ-YDIOB-4": the slot, then the code in groups of five.
inline std::string typed(int cid, const Code &code) {
    const std::string text = encode(code);
    std::string out = std::to_string(cid);
    for (size_t i = 0; i < text.size(); i += 5)
        out += "-" + text.substr(i, 5);
    return out;
}

// What the QR code holds. A phone's camera opens the device's web UI, which reads the fragment; a fragment is never
// sent over the network.
inline std::string url(const std::string &host, int cid, const Code &code) {
    return "http://" + host + "/#gm1." + std::to_string(cid) + "." + encode(code);
}

// Reads the typed form, the URL, or the URL's fragment alone. For clients; the device never parses a pairing string.
inline bool parse(const std::string &text, int &cid, Code &code) {
    const size_t hash = text.rfind('#');
    std::string body = hash == std::string::npos ? text : text.substr(hash + 1);
    std::string slot;
    std::string rest;
    if (body.rfind("gm1.", 0) == 0) {
        const size_t dot = body.find('.', 4);
        if (dot == std::string::npos)
            return false;
        slot = body.substr(4, dot - 4);
        rest = body.substr(dot + 1);
    } else {
        const size_t dash = body.find('-');
        if (dash == std::string::npos)
            return false;
        for (const char c : body.substr(0, dash)) {
            if (c != ' ')
                slot += c;
        }
        rest = body.substr(dash + 1);
    }
    uint64_t number = 0;
    if (!client_auth::parseDecimal(slot, 1, client_auth::MAX_CLIENTS, number) || !decode(rest, code))
        return false;
    cid = static_cast<int>(number);
    return true;
}

// The client's nonce: 16 bytes as 32 lower-case hex characters.
inline bool isNonce(const std::string &cn) {
    uint8_t bytes[NONCE_BYTES];
    return client_auth::fromHex(cn, bytes, sizeof(bytes));
}

// A client's name: 1 to 24 bytes of well-formed UTF-8 with no control characters.
inline bool isName(const std::string &name) {
    if (name.empty() || name.size() > MAX_NAME_BYTES)
        return false;
    for (size_t i = 0; i < name.size();) {
        const auto lead = static_cast<unsigned char>(name[i]);
        size_t length = 0;
        uint32_t point = 0;
        uint32_t smallest = 0; // an encoding longer than needed is not well formed
        if (lead < 0x80) {
            length = 1;
            point = lead;
        } else if ((lead & 0xe0) == 0xc0) {
            length = 2;
            point = lead & 0x1f;
            smallest = 0x80;
        } else if ((lead & 0xf0) == 0xe0) {
            length = 3;
            point = lead & 0x0f;
            smallest = 0x800;
        } else if ((lead & 0xf8) == 0xf0) {
            length = 4;
            point = lead & 0x07;
            smallest = 0x10000;
        } else {
            return false;
        }
        if (i + length > name.size())
            return false;
        for (size_t k = 1; k < length; k++) {
            const auto next = static_cast<unsigned char>(name[i + k]);
            if ((next & 0xc0) != 0x80)
                return false;
            point = point << 6 | (next & 0x3f);
        }
        const bool control = point < 0x20 || (point >= 0x7f && point < 0xa0);
        const bool surrogate = point >= 0xd800 && point <= 0xdfff;
        if (point < smallest || point > 0x10ffff || control || surrogate)
            return false;
        i += length;
    }
    return true;
}

// The name is last so that it cannot shift another field.
inline std::string proofMessage(int cid, const std::string &cn, const std::string &name) {
    return "gm1-pair\n" + std::to_string(cid) + "\n" + cn + "\n" + name;
}

inline std::string keyMessage(int cid, const std::string &cn) { return "gm1-key\n" + std::to_string(cid) + "\n" + cn; }

// What the client sends with POST /api/pair: 64 lower-case hex characters.
inline std::string proof(const Code &code, int cid, const std::string &cn, const std::string &name,
                         const client_auth::Hmac &hmac) {
    const client_auth::Digest digest = hmac(code.data(), code.size(), proofMessage(cid, cn, name));
    return client_auth::toHex(digest.data(), digest.size());
}

// The client's key, derived the same way on both sides.
inline client_auth::Key key(const Code &code, int cid, const std::string &cn, const client_auth::Hmac &hmac) {
    return hmac(code.data(), code.size(), keyMessage(cid, cn));
}

// The one pairing in progress: a slot, a code and a deadline, in RAM only. Times are milliseconds on any clock that
// only moves forward.
struct Window {
    bool open = false;
    int cid = 0;
    Code code{};
    uint64_t deadline = 0;

    void start(int slot, const Code &newCode, uint64_t now) {
        open = true;
        cid = slot;
        code = newCode;
        deadline = now + WINDOW_MS;
    }
    void close() {
        open = false;
        cid = 0;
        code.fill(0);
        deadline = 0;
    }
    bool isOpen(uint64_t now) const { return open && now < deadline; }
    uint32_t secondsLeft(uint64_t now) const { return isOpen(now) ? static_cast<uint32_t>((deadline - now + 999) / 1000) : 0; }

    // The fields of POST /api/pair, as text. On success fills clientKey and closes the window, so a code pairs once.
    // A failure leaves the window open until its deadline: closing it would let anyone on the network cancel a pairing.
    bool redeem(const std::string &cidText, const std::string &cn, const std::string &name, const std::string &proofHex,
                uint64_t now, const client_auth::Hmac &hmac, client_auth::Key &clientKey) {
        uint64_t slot = 0;
        if (!client_auth::parseDecimal(cidText, 1, client_auth::MAX_CLIENTS, slot) || !isNonce(cn) || !isName(name))
            return false; // the fields themselves are wrong: says nothing about this window
        // The proof is computed whether or not a window is open for that slot (against a code of zeros when not), so
        // the time an answer takes does not show that a pairing is in progress or for which slot.
        static const Code noCode{};
        const bool expected = isOpen(now) && static_cast<int>(slot) == cid;
        const bool matches =
            client_auth::constantTimeEquals(proof(expected ? code : noCode, static_cast<int>(slot), cn, name, hmac), proofHex);
        if (!expected || !matches)
            return false;
        client_auth::Digest derived = hmac(code.data(), code.size(), keyMessage(cid, cn));
        clientKey = derived;
        client_auth::wipe(derived.data(), derived.size()); // the caller's copy is now the only one
        close();
        return true;
    }
};

} // namespace pairing_code

#endif // PAIRINGCODE_H

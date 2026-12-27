// Unit tests: the one-time pairing code, how it is written, and how a client redeems it.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_pairing_code.

#include <unity.h>

#include "../client_auth_common/vectors.h"
#include "display/core/PairingCode.h"

using namespace pairing_code;
using client_auth::fromHex;
using client_auth::Key;
using client_auth::toHex;

void setUp() {}
void tearDown() {}

static Code codeOf(JsonVariantConst item) {
    Code code{};
    TEST_ASSERT_TRUE(fromHex(text(item["code_hex"]), code.data(), code.size()));
    return code;
}

void test_vectors_code_forms() {
    for (JsonVariantConst item : vectors()["cases"].as<JsonArrayConst>()) {
        const std::string label = text(item["label"]);
        const Code code = codeOf(item);
        const int cid = item["cid"];
        TEST_ASSERT_EQUAL_STRING_MESSAGE(text(item["code"]).c_str(), encode(code).c_str(), label.c_str());
        TEST_ASSERT_EQUAL_STRING_MESSAGE(text(item["typed"]).c_str(), typed(cid, code).c_str(), label.c_str());
        TEST_ASSERT_EQUAL_STRING_MESSAGE(text(item["url"]).c_str(), url("192.168.1.50", cid, code).c_str(), label.c_str());
        Code back{};
        TEST_ASSERT_TRUE_MESSAGE(decode(text(item["code"]), back), label.c_str());
        TEST_ASSERT_TRUE_MESSAGE(back == code, label.c_str());
    }
}

void test_vectors_proof_and_key() {
    for (JsonVariantConst item : vectors()["cases"].as<JsonArrayConst>()) {
        const std::string label = text(item["label"]);
        const Code code = codeOf(item);
        const int cid = item["cid"];
        TEST_ASSERT_TRUE_MESSAGE(isNonce(text(item["cn_hex"])), label.c_str());
        TEST_ASSERT_TRUE_MESSAGE(isName(text(item["name"])), label.c_str());
        TEST_ASSERT_EQUAL_STRING_MESSAGE(text(item["proof"]).c_str(),
                                         proof(code, cid, text(item["cn_hex"]), text(item["name"]), hostHmac).c_str(),
                                         label.c_str());
        const Key derived = key(code, cid, text(item["cn_hex"]), hostHmac);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(text(item["key_hex"]).c_str(), toHex(derived.data(), derived.size()).c_str(),
                                         label.c_str());
    }
}

void test_vectors_redeem() {
    for (JsonVariantConst item : vectors()["cases"].as<JsonArrayConst>()) {
        const std::string label = text(item["label"]);
        Window window;
        window.start(item["cid"], codeOf(item), 1000);
        Key derived{};
        TEST_ASSERT_TRUE_MESSAGE(window.redeem(std::to_string(item["cid"].as<int>()), text(item["cn_hex"]), text(item["name"]),
                                               text(item["proof"]), 2000, hostHmac, derived),
                                 label.c_str());
        TEST_ASSERT_EQUAL_STRING_MESSAGE(text(item["key_hex"]).c_str(), toHex(derived.data(), derived.size()).c_str(),
                                         label.c_str());
    }
}

void test_vectors_pairing_strings() {
    for (JsonVariantConst item : vectors()["good_pairing_strings"].as<JsonArrayConst>()) {
        int cid = 0;
        Code code{};
        TEST_ASSERT_TRUE_MESSAGE(parse(text(item["text"]), cid, code), text(item["why"]).c_str());
        TEST_ASSERT_EQUAL_MESSAGE(item["cid"].as<int>(), cid, text(item["why"]).c_str());
        TEST_ASSERT_EQUAL_STRING_MESSAGE(text(item["code_hex"]).c_str(), toHex(code.data(), code.size()).c_str(),
                                         text(item["why"]).c_str());
    }
    for (JsonVariantConst item : vectors()["bad_pairing_strings"].as<JsonArrayConst>()) {
        int cid = 0;
        Code code{};
        TEST_ASSERT_FALSE_MESSAGE(parse(text(item["text"]), cid, code), text(item["why"]).c_str());
    }
}

void test_base32_round_trips() {
    Code code{};
    for (int seed = 0; seed < 64; seed++) {
        for (size_t i = 0; i < code.size(); i++)
            code[i] = static_cast<uint8_t>(seed * 37 + i * 101 + (seed << (i % 5)));
        const std::string encoded = encode(code);
        TEST_ASSERT_EQUAL(CODE_CHARS, encoded.size());
        Code back{};
        TEST_ASSERT_TRUE(decode(encoded, back));
        TEST_ASSERT_TRUE(back == code);
    }
    Code ones;
    ones.fill(0xff);
    TEST_ASSERT_EQUAL_STRING("77777777777777777777777774", encode(ones).c_str());
}

void test_nonce() {
    TEST_ASSERT_TRUE(isNonce("101112131415161718191a1b1c1d1e1f"));
    TEST_ASSERT_FALSE(isNonce("101112131415161718191A1B1C1D1E1F")); // upper case
    TEST_ASSERT_FALSE(isNonce("101112131415161718191a1b1c1d1e"));   // short
    TEST_ASSERT_FALSE(isNonce("101112131415161718191a1b1c1d1e1f00"));
    TEST_ASSERT_FALSE(isNonce("101112131415161718191a1b1c1d1e1g"));
    TEST_ASSERT_FALSE(isNonce(""));
}

void test_name() {
    TEST_ASSERT_TRUE(isName("bridge"));
    TEST_ASSERT_TRUE(isName("x"));
    TEST_ASSERT_TRUE(isName("Kitchen iPad"));
    TEST_ASSERT_TRUE(isName(std::string(24, 'a')));
    TEST_ASSERT_TRUE(isName("\xf0\x9f\x98\x80")); // U+1F600
    TEST_ASSERT_FALSE(isName(""));
    TEST_ASSERT_FALSE(isName(std::string(25, 'a')));
    TEST_ASSERT_FALSE(isName("a\nb"));                 // would add a line to the proof message
    TEST_ASSERT_FALSE(isName(std::string("a\0b", 3))); // NUL
    TEST_ASSERT_FALSE(isName("a\tb"));
    TEST_ASSERT_FALSE(isName("a\x7f"));            // DEL
    TEST_ASSERT_FALSE(isName("a\xc2\x85"));        // U+0085, a C1 control
    TEST_ASSERT_FALSE(isName("\xc0\x80"));         // NUL written in two bytes
    TEST_ASSERT_FALSE(isName("\xe0\x80\xaf"));     // "/" written in three bytes
    TEST_ASSERT_FALSE(isName("\xed\xa0\x80"));     // a surrogate
    TEST_ASSERT_FALSE(isName("\xf4\x90\x80\x80")); // above U+10FFFF
    TEST_ASSERT_FALSE(isName("abc\xe2\x82"));      // cut off in the middle of a character
    TEST_ASSERT_FALSE(isName("\x80"));             // a continuation byte alone
    TEST_ASSERT_FALSE(isName("\xff"));
}

struct Pairing {
    Code code{};
    std::string cn = "101112131415161718191a1b1c1d1e1f";
    std::string name = "bridge";
    Window window;
    Key derived{};

    Pairing() {
        for (size_t i = 0; i < code.size(); i++)
            code[i] = static_cast<uint8_t>(i);
        window.start(3, code, 0);
    }
    std::string rightProof() const { return proof(code, 3, cn, name, hostHmac); }
    bool redeem(const std::string &cid, const std::string &proofHex, uint64_t now) {
        return window.redeem(cid, cn, name, proofHex, now, hostHmac, derived);
    }
};

void test_window_pairs_once() {
    Pairing p;
    TEST_ASSERT_TRUE(p.window.isOpen(1));
    TEST_ASSERT_TRUE(p.redeem("3", p.rightProof(), 1));
    TEST_ASSERT_FALSE(p.window.isOpen(2));
    TEST_ASSERT_FALSE(p.redeem("3", p.rightProof(), 2));
    const Code zeros{};
    TEST_ASSERT_TRUE(p.window.code == zeros); // the code is not kept after use
}

void test_window_survives_failures() {
    Pairing p;
    std::string wrong = p.rightProof();
    wrong[0] = wrong[0] == '0' ? '1' : '0';
    TEST_ASSERT_FALSE(p.redeem("3", wrong, 10));
    TEST_ASSERT_FALSE(p.redeem("3", "", 10));
    TEST_ASSERT_FALSE(p.redeem("4", p.rightProof(), 10));  // another slot
    TEST_ASSERT_FALSE(p.redeem("03", p.rightProof(), 10)); // the slot written another way
    TEST_ASSERT_FALSE(p.redeem("", p.rightProof(), 10));
    TEST_ASSERT_FALSE(p.redeem("3", proof(p.code, 3, p.cn, "other", hostHmac), 10)); // proof for another name
    TEST_ASSERT_TRUE(p.window.isOpen(10));
    TEST_ASSERT_TRUE(p.redeem("3", p.rightProof(), 11));
}

void test_window_refuses_bad_fields_even_with_a_matching_proof() {
    Pairing p;
    p.cn = "101112131415161718191A1B1C1D1E1F";
    TEST_ASSERT_FALSE(p.redeem("3", p.rightProof(), 1));
    p.cn = "101112131415161718191a1b1c1d1e1f";
    p.name = "two\nlines";
    TEST_ASSERT_FALSE(p.redeem("3", p.rightProof(), 1));
    p.name = "";
    TEST_ASSERT_FALSE(p.redeem("3", p.rightProof(), 1));
    TEST_ASSERT_TRUE(p.window.isOpen(1));
}

void test_window_expires() {
    Pairing p;
    TEST_ASSERT_EQUAL(120, p.window.secondsLeft(0));
    TEST_ASSERT_EQUAL(120, p.window.secondsLeft(1));
    TEST_ASSERT_EQUAL(1, p.window.secondsLeft(WINDOW_MS - 1));
    TEST_ASSERT_TRUE(p.window.isOpen(WINDOW_MS - 1));
    TEST_ASSERT_FALSE(p.window.isOpen(WINDOW_MS));
    TEST_ASSERT_EQUAL(0, p.window.secondsLeft(WINDOW_MS));
    TEST_ASSERT_FALSE(p.redeem("3", p.rightProof(), WINDOW_MS));
}

void test_window_closed_by_default_and_on_close() {
    Window window;
    Key derived{};
    TEST_ASSERT_FALSE(window.isOpen(0));
    TEST_ASSERT_FALSE(window.redeem("1", "101112131415161718191a1b1c1d1e1f", "x", std::string(64, '0'), 0, hostHmac, derived));
    Pairing p;
    p.window.close();
    TEST_ASSERT_FALSE(p.redeem("3", p.rightProof(), 1));
}

// One proof computation per well-formed request, whether or not a window is open and whichever slot is named, so
// timing does not show that a pairing is in progress.
void test_redeem_does_the_same_work_with_or_without_a_window() {
    int calls = 0;
    const client_auth::Hmac counting = [&calls](const uint8_t *key, size_t keyLen, const std::string &message) {
        calls++;
        return hostHmac(key, keyLen, message);
    };
    Pairing p;
    Key derived{};
    const std::string wrong(64, '0');
    TEST_ASSERT_FALSE(p.window.redeem("3", p.cn, p.name, wrong, 1, counting, derived)); // open, right slot
    TEST_ASSERT_EQUAL(1, calls);
    TEST_ASSERT_FALSE(p.window.redeem("4", p.cn, p.name, wrong, 1, counting, derived)); // open, another slot
    TEST_ASSERT_EQUAL(2, calls);
    Window closed;
    TEST_ASSERT_FALSE(closed.redeem("3", p.cn, p.name, wrong, 1, counting, derived)); // no window
    TEST_ASSERT_EQUAL(3, calls);
    TEST_ASSERT_FALSE(p.window.redeem("3", p.cn, p.name, wrong, WINDOW_MS, counting, derived)); // expired
    TEST_ASSERT_EQUAL(4, calls);
    // A proof that is right for a code of zeros does not pair when no window is open.
    const Code zeros{};
    TEST_ASSERT_FALSE(closed.redeem("3", p.cn, p.name, proof(zeros, 3, p.cn, p.name, hostHmac), 1, hostHmac, derived));
    TEST_ASSERT_FALSE(p.window.redeem("4", p.cn, p.name, proof(zeros, 4, p.cn, p.name, hostHmac), 1, hostHmac, derived));
}

void test_new_window_replaces_the_old_code() {
    Pairing p;
    const std::string oldProof = p.rightProof();
    Code other = p.code;
    other[0] ^= 0xff;
    p.window.start(3, other, 5);
    TEST_ASSERT_FALSE(p.redeem("3", oldProof, 6));
    p.code = other;
    TEST_ASSERT_TRUE(p.redeem("3", p.rightProof(), 6));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_vectors_code_forms);
    RUN_TEST(test_vectors_proof_and_key);
    RUN_TEST(test_vectors_redeem);
    RUN_TEST(test_vectors_pairing_strings);
    RUN_TEST(test_base32_round_trips);
    RUN_TEST(test_nonce);
    RUN_TEST(test_name);
    RUN_TEST(test_window_pairs_once);
    RUN_TEST(test_window_survives_failures);
    RUN_TEST(test_window_refuses_bad_fields_even_with_a_matching_proof);
    RUN_TEST(test_window_expires);
    RUN_TEST(test_window_closed_by_default_and_on_close);
    RUN_TEST(test_redeem_does_the_same_work_with_or_without_a_window);
    RUN_TEST(test_new_window_replaces_the_old_code);
    return UNITY_END();
}

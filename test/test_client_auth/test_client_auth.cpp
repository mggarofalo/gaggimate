// Unit tests: which requests the display's web server takes as coming from a paired client.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_client_auth.

#include <filesystem>
#include <new>
#include <regex>
#include <set>
#include <unity.h>

#include "../client_auth_common/vectors.h"
#include "display/core/ClientAuth.h"

using namespace client_auth;

void setUp() {}
void tearDown() {}

static Key keyOf(JsonVariantConst item) {
    Key key{};
    TEST_ASSERT_TRUE(fromHex(text(item["key_hex"]), key.data(), key.size()));
    return key;
}

// One paired client in slot `cid`, checked against `boot`.
struct Device {
    int cid;
    Key key;
    std::string boot;
    bool required = false;
    std::array<ReplayWindow, MAX_CLIENTS> windows{};

    Verdict check(const Request &request) {
        return client_auth::check(
            request, required, boot, [this](int slot) { return slot == cid ? &key : nullptr; }, windows, hostHmac);
    }
    std::string token(uint64_t ctr, const std::string &method, const std::string &path) const {
        return "v1." + std::to_string(cid) + "." + std::to_string(ctr) + "." +
               requestMac(key, boot, cid, ctr, method, path, hostHmac);
    }
};

static Request withHeader(const std::string &method, const std::string &path, const std::string &token) {
    Request request;
    request.method = method;
    request.path = path;
    request.hasHeader = true;
    request.header = token;
    return request;
}

static Request withParam(const std::string &method, const std::string &path, const std::string &token) {
    Request request;
    request.method = method;
    request.path = path;
    request.hasParam = true;
    request.param = token;
    return request;
}

static Request bare(const std::string &method, const std::string &path) {
    Request request;
    request.method = method;
    request.path = path;
    return request;
}

static Device device() {
    Device d{3, {}, "0123456789abcdef", false};
    for (size_t i = 0; i < d.key.size(); i++)
        d.key[i] = static_cast<uint8_t>(i * 7 + 1);
    return d;
}

void test_vectors_mac_and_token() {
    for (JsonVariantConst item : vectors()["cases"].as<JsonArrayConst>()) {
        const std::string label = text(item["label"]);
        const Key key = keyOf(item);
        const int cid = item["cid"];
        const uint64_t ctr = item["ctr"];
        TEST_ASSERT_EQUAL_STRING_MESSAGE(
            text(item["mac"]).c_str(),
            requestMac(key, text(item["boot"]), cid, ctr, text(item["method"]), text(item["path"]), hostHmac).c_str(),
            label.c_str());
        Token token;
        TEST_ASSERT_TRUE_MESSAGE(parseToken(text(item["token"]), token), label.c_str());
        TEST_ASSERT_EQUAL_MESSAGE(cid, token.cid, label.c_str());
        TEST_ASSERT_TRUE_MESSAGE(ctr == token.ctr, label.c_str());
        TEST_ASSERT_EQUAL_STRING_MESSAGE(text(item["mac"]).c_str(), token.mac.c_str(), label.c_str());
    }
}

void test_vectors_tokens_are_accepted_once() {
    for (JsonVariantConst item : vectors()["cases"].as<JsonArrayConst>()) {
        Device d{item["cid"], keyOf(item), text(item["boot"]), true};
        const Request request = withHeader(text(item["method"]), text(item["path"]), text(item["token"]));
        TEST_ASSERT_TRUE_MESSAGE(d.check(request) == Verdict::Signed, text(item["label"]).c_str());
        TEST_ASSERT_TRUE_MESSAGE(d.check(request) == Verdict::Replay, text(item["label"]).c_str());
    }
}

void test_vectors_bad_tokens() {
    Device d = device();
    for (JsonVariantConst item : vectors()["bad_tokens"].as<JsonArrayConst>()) {
        Token token;
        TEST_ASSERT_FALSE_MESSAGE(parseToken(text(item["token"]), token), text(item["why"]).c_str());
        TEST_ASSERT_TRUE_MESSAGE(d.check(withHeader("GET", "/api/status", text(item["token"]))) == Verdict::Malformed,
                                 text(item["why"]).c_str());
    }
}

void test_vectors_paths() {
    for (JsonVariantConst item : vectors()["paths"].as<JsonArrayConst>())
        TEST_ASSERT_EQUAL_MESSAGE(item["protected"].as<bool>(), isProtected(text(item["path"])), text(item["path"]).c_str());
}

void test_vectors_replay() {
    TEST_ASSERT_EQUAL(vectors()["window"].as<size_t>(), REPLAY_WINDOW);
    for (JsonVariantConst sequence : vectors()["replay"].as<JsonArrayConst>()) {
        ReplayWindow window;
        for (JsonVariantConst step : sequence["steps"].as<JsonArrayConst>()) {
            if (step["repair"] | false) {
                window.clear();
                continue;
            }
            const uint64_t ctr = step["ctr"];
            const std::string where = text(sequence["label"]) + ", counter " + std::to_string(ctr);
            TEST_ASSERT_EQUAL_MESSAGE(step["accept"].as<bool>(), window.accept(ctr), where.c_str());
        }
    }
}

void test_requirement_off() {
    Device d = device();
    TEST_ASSERT_TRUE(d.check(bare("GET", "/api/status")) == Verdict::Unsigned);
    TEST_ASSERT_TRUE(d.check(bare("GET", "/ws")) == Verdict::Unsigned);
    TEST_ASSERT_TRUE(d.check(bare("GET", "/")) == Verdict::Public);
    TEST_ASSERT_TRUE(isAllowed(Verdict::Unsigned));
    // A token that is presented is still checked.
    TEST_ASSERT_TRUE(d.check(withHeader("GET", "/api/status", d.token(10, "GET", "/api/status"))) == Verdict::Signed);
    TEST_ASSERT_TRUE(d.check(withHeader("GET", "/api/status", d.token(11, "GET", "/api/settings"))) == Verdict::BadMac);
    TEST_ASSERT_FALSE(isAllowed(Verdict::BadMac));
}

void test_requirement_on() {
    Device d = device();
    d.required = true;
    TEST_ASSERT_TRUE(d.check(bare("GET", "/api/status")) == Verdict::Unpaired);
    TEST_ASSERT_TRUE(d.check(bare("GET", "/ws")) == Verdict::Unpaired);
    TEST_ASSERT_TRUE(d.check(bare("POST", "/api/settings")) == Verdict::Unpaired);
    TEST_ASSERT_FALSE(isAllowed(Verdict::Unpaired));
    TEST_ASSERT_TRUE(d.check(bare("GET", "/")) == Verdict::Public);
    TEST_ASSERT_TRUE(d.check(bare("GET", "/api/auth")) == Verdict::Public);
    TEST_ASSERT_TRUE(d.check(bare("POST", "/api/pair")) == Verdict::Public);
    TEST_ASSERT_TRUE(d.check(withHeader("POST", "/api/settings", d.token(1, "POST", "/api/settings"))) == Verdict::Signed);
    TEST_ASSERT_TRUE(d.check(withParam("GET", "/ws", d.token(2, "GET", "/ws"))) == Verdict::Signed);
}

// A display with no client paired, as in first-time setup, gets no exception either: the switch decides.
void test_no_clients_paired() {
    Device d = device();
    const auto check = [&d](const Request &request) {
        return client_auth::check(
            request, d.required, d.boot, [](int) -> const Key * { return nullptr; }, d.windows, hostHmac);
    };
    TEST_ASSERT_TRUE(check(bare("POST", "/api/settings")) == Verdict::Unsigned);
    TEST_ASSERT_TRUE(check(bare("GET", "/ws")) == Verdict::Unsigned);
    d.required = true;
    TEST_ASSERT_TRUE(check(bare("POST", "/api/settings")) == Verdict::Unpaired);
    TEST_ASSERT_TRUE(check(bare("GET", "/ws")) == Verdict::Unpaired);
    TEST_ASSERT_TRUE(check(bare("POST", "/api/pair")) == Verdict::Public); // so the first client can still pair
    TEST_ASSERT_TRUE(check(withHeader("GET", "/api/status", d.token(1, "GET", "/api/status"))) == Verdict::UnknownClient);
}

void test_public_paths_ignore_tokens() {
    Device d = device();
    d.required = true;
    TEST_ASSERT_TRUE(d.check(withHeader("GET", "/index.html", "nonsense")) == Verdict::Public);
    // A token on a public path is not spent.
    const std::string token = d.token(5, "GET", "/api/status");
    TEST_ASSERT_TRUE(d.check(withParam("GET", "/", token)) == Verdict::Public);
    TEST_ASSERT_TRUE(d.check(withHeader("GET", "/api/status", token)) == Verdict::Signed);
}

void test_token_in_header_and_parameter_is_refused() {
    Device d = device();
    Request request = withHeader("GET", "/api/status", d.token(1, "GET", "/api/status"));
    request.hasParam = true;
    request.param = d.token(2, "GET", "/api/status");
    TEST_ASSERT_TRUE(d.check(request) == Verdict::Malformed);
    // An empty header is still a header.
    TEST_ASSERT_TRUE(d.check(withHeader("GET", "/api/status", "")) == Verdict::Malformed);
}

void test_mac_covers_every_field() {
    Device d = device();
    Device other = device();
    other.boot = "fedcba9876543210";
    other.key[0] ^= 1;
    const std::string token = d.token(7, "GET", "/api/status");
    TEST_ASSERT_TRUE(d.check(withHeader("POST", "/api/status", token)) == Verdict::BadMac); // method
    TEST_ASSERT_TRUE(d.check(withHeader("GET", "/api/status/", token)) == Verdict::BadMac); // path
    std::string bumped = token;                                                             // counter: 7 -> 8, same MAC
    bumped[5] = '8';
    TEST_ASSERT_TRUE(d.check(withHeader("GET", "/api/status", bumped)) == Verdict::BadMac);
    Device rebooted = d;
    rebooted.boot = "fedcba9876543210";
    TEST_ASSERT_TRUE(rebooted.check(withHeader("GET", "/api/status", token)) == Verdict::BadMac); // boot
    Device rekeyed = d;
    rekeyed.key[31] ^= 0x80;
    TEST_ASSERT_TRUE(rekeyed.check(withHeader("GET", "/api/status", token)) == Verdict::BadMac); // key
    // None of that spent the counter.
    TEST_ASSERT_TRUE(d.check(withHeader("GET", "/api/status", token)) == Verdict::Signed);
}

void test_checks_run_in_order() {
    Device d = device();
    const std::string mac(64, 'a');
    TEST_ASSERT_TRUE(d.check(withHeader("GET", "/api/status", "v1.9.1." + mac)) == Verdict::Malformed);
    TEST_ASSERT_TRUE(d.check(withHeader("GET", "/api/status", "v1.4.1." + mac)) == Verdict::UnknownClient);
    TEST_ASSERT_TRUE(d.check(withHeader("GET", "/api/status", "v1.3.1." + mac)) == Verdict::BadMac);
    TEST_ASSERT_TRUE(d.check(withHeader("GET", "/api/status", d.token(1, "GET", "/api/status"))) == Verdict::Signed);
    TEST_ASSERT_TRUE(d.check(withHeader("GET", "/api/status", d.token(1, "GET", "/api/status"))) == Verdict::Replay);
    TEST_ASSERT_EQUAL_STRING("malformed", reason(Verdict::Malformed));
    TEST_ASSERT_EQUAL_STRING("bad-mac", reason(Verdict::UnknownClient)); // one reason: no hint which slots are used
    TEST_ASSERT_EQUAL_STRING("bad-mac", reason(Verdict::BadMac));
    TEST_ASSERT_EQUAL_STRING("replay", reason(Verdict::Replay));
    TEST_ASSERT_EQUAL_STRING("unpaired", reason(Verdict::Unpaired));
}

void test_forged_token_does_not_move_the_window() {
    Device d = device();
    TEST_ASSERT_TRUE(d.check(withHeader("GET", "/api/status", d.token(100, "GET", "/api/status"))) == Verdict::Signed);
    const std::string forged = "v1.3." + std::to_string(MAX_COUNTER) + "." + std::string(64, '0');
    for (int i = 0; i < 40; i++)
        TEST_ASSERT_TRUE(d.check(withHeader("GET", "/api/status", forged)) == Verdict::BadMac);
    TEST_ASSERT_TRUE(d.check(withHeader("GET", "/api/status", d.token(101, "GET", "/api/status"))) == Verdict::Signed);
}

void test_each_client_has_its_own_window() {
    std::array<ReplayWindow, MAX_CLIENTS> windows{};
    TEST_ASSERT_TRUE(windows[0].accept(50));
    TEST_ASSERT_TRUE(windows[1].accept(50));
    TEST_ASSERT_FALSE(windows[0].accept(50));
}

void test_empty_slot_costs_one_mac_like_a_used_one() {
    Device d = device();
    int calls = 0;
    const Hmac counting = [&calls](const uint8_t *key, size_t keyLen, const std::string &message) {
        calls++;
        return hostHmac(key, keyLen, message);
    };
    const auto verdictFor = [&](const std::string &token) {
        return client_auth::check(
            withHeader("GET", "/api/status", token), d.required, d.boot, [&d](int slot) { return slot == d.cid ? &d.key : nullptr; },
            d.windows, counting);
    };
    TEST_ASSERT_TRUE(verdictFor("v1.3.1." + std::string(64, 'a')) == Verdict::BadMac);
    TEST_ASSERT_EQUAL(1, calls);
    TEST_ASSERT_TRUE(verdictFor("v1.4.1." + std::string(64, 'a')) == Verdict::UnknownClient);
    TEST_ASSERT_EQUAL(2, calls);
    // A MAC that is right for a key of zeros still does not get into an empty slot.
    const Key zeros{};
    const std::string forged = "v1.4.9." + requestMac(zeros, d.boot, 4, 9, "GET", "/api/status", hostHmac);
    TEST_ASSERT_TRUE(verdictFor(forged) == Verdict::UnknownClient);
}

void test_check_reports_who_signed() {
    Device d = device();
    const auto slotOf = [&d](const Request &request) {
        int signedBy = -1;
        client_auth::check(
            request, d.required, d.boot, [&d](int slot) { return slot == d.cid ? &d.key : nullptr; }, d.windows, hostHmac, &signedBy);
        return signedBy;
    };
    TEST_ASSERT_EQUAL(3, slotOf(withParam("GET", "/ws", d.token(1, "GET", "/ws"))));
    TEST_ASSERT_EQUAL(0, slotOf(withParam("GET", "/ws", d.token(1, "GET", "/ws")))); // a replay signs nothing
    TEST_ASSERT_EQUAL(0, slotOf(bare("GET", "/ws")));
    TEST_ASSERT_EQUAL(0, slotOf(withParam("GET", "/ws", d.token(2, "GET", "/api/status"))));
    TEST_ASSERT_EQUAL(0, slotOf(bare("GET", "/")));
}

void test_which_open_sockets_may_stay() {
    const bool off = false, on = true;
    TEST_ASSERT_TRUE(socketMayStay(0, off, false));  // unsigned, not required
    TEST_ASSERT_FALSE(socketMayStay(0, on, false));  // unsigned when the switch is turned on
    TEST_ASSERT_TRUE(socketMayStay(3, on, true));    // signed by a paired client
    TEST_ASSERT_FALSE(socketMayStay(3, on, false));  // its client was revoked
    TEST_ASSERT_FALSE(socketMayStay(3, off, false)); // revoked: closed even while pairing is not required
    TEST_ASSERT_TRUE(socketMayStay(3, off, true));
}

void test_wipe() {
    uint8_t bytes[5] = {1, 2, 3, 4, 5};
    wipe(bytes, 4);
    const uint8_t expected[5] = {0, 0, 0, 0, 5};
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, bytes, 5);
    alignas(Wiped<Key>) unsigned char storage[sizeof(Wiped<Key>)];
    auto *held = new (storage) Wiped<Key>();
    held->value.fill(0xab);
    held->~Wiped();
    for (const unsigned char byte : storage)
        TEST_ASSERT_EQUAL_UINT8(0, byte);
}

void test_decimal_numbers() {
    uint64_t value = 0;
    TEST_ASSERT_TRUE(parseDecimal("1", 1, 8, value));
    TEST_ASSERT_TRUE(parseDecimal("9007199254740991", 1, MAX_COUNTER, value));
    TEST_ASSERT_TRUE(value == MAX_COUNTER);
    TEST_ASSERT_FALSE(parseDecimal("9007199254740992", 1, MAX_COUNTER, value));
    TEST_ASSERT_FALSE(parseDecimal("18446744073709551616", 1, UINT64_MAX, value)); // 2^64
    TEST_ASSERT_TRUE(parseDecimal("18446744073709551615", 1, UINT64_MAX, value));
    TEST_ASSERT_FALSE(parseDecimal("", 0, 9, value));
    TEST_ASSERT_FALSE(parseDecimal("01", 0, 9, value));
    TEST_ASSERT_FALSE(parseDecimal("+1", 0, 9, value));
    TEST_ASSERT_FALSE(parseDecimal("1 ", 0, 9, value));
    TEST_ASSERT_TRUE(parseDecimal("0", 0, 9, value));
}

void test_hex_and_compare() {
    const uint8_t bytes[] = {0x00, 0x9f, 0xa0, 0xff};
    TEST_ASSERT_EQUAL_STRING("009fa0ff", toHex(bytes, sizeof(bytes)).c_str());
    uint8_t back[4];
    TEST_ASSERT_TRUE(fromHex("009fa0ff", back, sizeof(back)));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(bytes, back, 4);
    TEST_ASSERT_FALSE(fromHex("009FA0FF", back, sizeof(back)));
    TEST_ASSERT_FALSE(fromHex("009fa0f", back, sizeof(back)));
    TEST_ASSERT_FALSE(fromHex("009fa0ffaa", back, sizeof(back)));
    TEST_ASSERT_TRUE(constantTimeEquals("abc", "abc"));
    TEST_ASSERT_FALSE(constantTimeEquals("abc", "abd"));
    TEST_ASSERT_FALSE(constantTimeEquals("abc", "abcd"));
    TEST_ASSERT_TRUE(constantTimeEquals("", ""));
}

// RFC 4231 test case 2: the host HMAC that the other tests lean on.
void test_host_hmac_known_answer() {
    const std::string key = "Jefe";
    const Digest digest = hostHmac(reinterpret_cast<const uint8_t *>(key.data()), key.size(), "what do ya want for nothing?");
    TEST_ASSERT_EQUAL_STRING("5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843",
                             toHex(digest.data(), digest.size()).c_str());
}

// Every route the firmware registers must be one this suite knows about. Routes under /api/ and /ws need a token;
// the others are public, and a new public route (from a rebase onto upstream, say) has to be looked at: if it reads or
// changes anything, it belongs under /api/. Reads the route literals from the plugin sources.
void test_registered_routes_are_classified() {
    namespace fs = std::filesystem;
    const std::string here = __FILE__;
    fs::path plugins = fs::path(here).parent_path() / "../../src/display/plugins";
    if (!fs::exists(plugins))
        plugins = "src/display/plugins";
    TEST_ASSERT_TRUE_MESSAGE(fs::exists(plugins), "src/display/plugins not found");

    const std::set<std::string> knownPublic = {
        "/connecttest.txt", "/wpad.dat",    "/generate_204", "/redirect", "/hotspot-detect.html",
        "/canonical.html",  "/success.txt", "/ncsi.txt",     "/api/auth", "/api/pair"};
    // on("/x", on(AsyncURIMatcher::prefix("/x", serveStatic("/x", ROUTE_X = "/x", and the WebSocket's ws("/x").
    const std::regex literal(
        R"re((?:\bon\(\s*(?:AsyncURIMatcher::prefix\(\s*)?|\bserveStatic\(\s*|\bROUTE_\w+\s*=\s*|\bws\()"(/[^"]*)")re");
    // A route given as anything but a literal or a ROUTE_ constant would slip past the pattern above.
    const std::regex call(R"re(\bserver\s*(?:\.|->)\s*on\(\s*([^,\s)]+))re");
    const std::regex knownArgument(R"re(^(?:"/|AsyncURIMatcher::prefix\((?:"/|gbs::ROUTE_)|gbs::ROUTE_))re");

    std::set<std::string> routes;
    std::string problems; // asserted after the loops: Unity leaves a failing test with longjmp
    for (const auto &entry : fs::recursive_directory_iterator(plugins)) {
        const std::string ext = entry.path().extension().string();
        if (ext != ".cpp" && ext != ".h")
            continue;
        std::ifstream file(entry.path());
        std::stringstream buffer;
        buffer << file.rdbuf();
        const std::string source = buffer.str();
        for (std::sregex_iterator it(source.begin(), source.end(), literal), end; it != end; ++it)
            routes.insert((*it)[1].str());
        for (std::sregex_iterator it(source.begin(), source.end(), call), end; it != end; ++it) {
            const std::string argument = (*it)[1].str();
            if (!std::regex_search(argument, knownArgument))
                problems += "route not given as a literal: " + argument + " in " + entry.path().filename().string() + "; ";
        }
    }
    if (routes.size() < 20)
        problems += "too few routes found, the patterns no longer match the sources; ";
    for (const char *expected : {"/ws", "/api/settings", "/api/history/", "/api/profiles/image", "/api/v2/scripts/execute"}) {
        if (routes.count(expected) == 0)
            problems += std::string("route not found: ") + expected + "; ";
    }
    for (const auto &route : routes) {
        if (!isProtected(route) && knownPublic.count(route) == 0)
            problems += "unknown public route: " + route + "; ";
    }
    TEST_ASSERT_EQUAL_STRING("", problems.c_str());
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_host_hmac_known_answer);
    RUN_TEST(test_vectors_mac_and_token);
    RUN_TEST(test_vectors_tokens_are_accepted_once);
    RUN_TEST(test_vectors_bad_tokens);
    RUN_TEST(test_vectors_paths);
    RUN_TEST(test_vectors_replay);
    RUN_TEST(test_requirement_off);
    RUN_TEST(test_requirement_on);
    RUN_TEST(test_no_clients_paired);
    RUN_TEST(test_public_paths_ignore_tokens);
    RUN_TEST(test_token_in_header_and_parameter_is_refused);
    RUN_TEST(test_mac_covers_every_field);
    RUN_TEST(test_checks_run_in_order);
    RUN_TEST(test_forged_token_does_not_move_the_window);
    RUN_TEST(test_each_client_has_its_own_window);
    RUN_TEST(test_empty_slot_costs_one_mac_like_a_used_one);
    RUN_TEST(test_check_reports_who_signed);
    RUN_TEST(test_which_open_sockets_may_stay);
    RUN_TEST(test_wipe);
    RUN_TEST(test_decimal_numbers);
    RUN_TEST(test_hex_and_compare);
    RUN_TEST(test_registered_routes_are_classified);
    return UNITY_END();
}

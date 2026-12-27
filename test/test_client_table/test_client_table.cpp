// Unit tests: the paired-client table and its stored form.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_client_table.

#include <unity.h>

#include "display/core/ClientTable.h"

using namespace client_table;
using client_auth::Key;

void setUp() {}
void tearDown() {}

static Key keyFilled(uint8_t start) {
    Key key{};
    for (size_t i = 0; i < key.size(); i++)
        key[i] = static_cast<uint8_t>(start + i);
    return key;
}

static void assertSame(const Table &a, const Table &b) {
    TEST_ASSERT_EQUAL(a.requirePairing, b.requirePairing);
    for (size_t i = 0; i < a.clients.size(); i++) {
        TEST_ASSERT_EQUAL(a.clients[i].used, b.clients[i].used);
        TEST_ASSERT_EQUAL_STRING(a.clients[i].name.c_str(), b.clients[i].name.c_str());
        TEST_ASSERT_TRUE(a.clients[i].key == b.clients[i].key);
    }
}

void test_empty_table() {
    const Table table;
    TEST_ASSERT_FALSE(table.requirePairing);
    TEST_ASSERT_EQUAL(1, table.freeSlot());
    TEST_ASSERT_NULL(table.find(1));
    const std::string stored = encode(table);
    TEST_ASSERT_EQUAL(916, stored.size());
    TEST_ASSERT_EQUAL_STRING("0100", stored.substr(0, 4).c_str());
    Table back;
    back.requirePairing = true;
    TEST_ASSERT_TRUE(decode(stored, back));
    assertSame(table, back);
}

void test_round_trip() {
    Table table;
    table.requirePairing = true;
    table.put(1, "bridge", keyFilled(1));
    table.put(3, "Kitchen iPad", keyFilled(0x80));
    table.put(8, std::string(24, 'z'), keyFilled(0xe0));
    Table back;
    TEST_ASSERT_TRUE(decode(encode(table), back));
    assertSame(table, back);
    TEST_ASSERT_EQUAL_STRING("bridge", back.find(1)->name.c_str());
    TEST_ASSERT_NULL(back.find(2));
    TEST_ASSERT_EQUAL(24, back.find(8)->name.size());
}

void test_full_table_round_trip() {
    Table table;
    for (int cid = 1; cid <= client_auth::MAX_CLIENTS; cid++)
        table.put(cid, "client " + std::to_string(cid), keyFilled(static_cast<uint8_t>(cid * 31)));
    TEST_ASSERT_EQUAL(0, table.freeSlot());
    Table back;
    TEST_ASSERT_TRUE(decode(encode(table), back));
    assertSame(table, back);
}

void test_slots() {
    Table table;
    table.put(1, "a", keyFilled(1));
    table.put(2, "b", keyFilled(2));
    TEST_ASSERT_EQUAL(3, table.freeSlot());
    table.remove(1);
    TEST_ASSERT_EQUAL(1, table.freeSlot()); // the lowest free slot is used again
    TEST_ASSERT_NULL(table.find(1));
    TEST_ASSERT_NOT_NULL(table.find(2));
    const Key zeros{};
    TEST_ASSERT_TRUE(table.clients[0].key == zeros); // a revoked key is not kept
    TEST_ASSERT_NULL(table.find(0));
    TEST_ASSERT_NULL(table.find(9));
    TEST_ASSERT_NULL(table.find(-1));
    table.remove(0);
    table.remove(9);
}

void test_name_is_cut_to_24_bytes() {
    Table table;
    table.put(1, std::string(30, 'n'), keyFilled(1));
    TEST_ASSERT_EQUAL(24, table.find(1)->name.size());
}

static std::string withByte(std::string stored, size_t byteIndex, const char *hex) {
    stored.replace(byteIndex * 2, 2, hex);
    return stored;
}

void test_unreadable_data_is_refused_and_changes_nothing() {
    Table table;
    table.requirePairing = true;
    table.put(2, "bridge", keyFilled(9));
    const std::string good = encode(table);

    Table target;
    target.put(5, "kept", keyFilled(3));
    const auto refused = [&target](const std::string &stored) {
        const bool ok = decode(stored, target);
        return !ok && target.find(5) != nullptr && target.find(2) == nullptr && !target.requirePairing;
    };
    TEST_ASSERT_TRUE(refused(""));
    TEST_ASSERT_TRUE(refused(good.substr(0, good.size() - 2))); // truncated
    TEST_ASSERT_TRUE(refused(good.substr(0, good.size() - 1))); // odd length
    TEST_ASSERT_TRUE(refused(good + "00"));
    TEST_ASSERT_TRUE(refused(withByte(good, 0, "02"))); // another version
    TEST_ASSERT_TRUE(refused(withByte(good, 0, "00")));
    TEST_ASSERT_TRUE(refused(withByte(good, 1, "02")));                    // the switch is neither off nor on
    TEST_ASSERT_TRUE(refused(withByte(good, 2, "02")));                    // slot 1's used flag
    TEST_ASSERT_TRUE(refused(withByte(good, 2 + RECORD_BYTES + 1, "00"))); // slot 2 used, name empty
    TEST_ASSERT_TRUE(refused(withByte(good, 10, "ZZ")));                   // not hex
    TEST_ASSERT_TRUE(refused(withByte(good, 10, "AB")));                   // upper case is not what encode() writes
    TEST_ASSERT_TRUE(refused("not hex at all"));
    TEST_ASSERT_TRUE(decode(good, target));
    assertSame(table, target);
}

void test_unused_records_are_ignored() {
    // Leftover bytes in an unused record do not make a client.
    std::string stored = encode(Table{});
    stored = withByte(stored, 2 + 5, "41");
    Table back;
    TEST_ASSERT_TRUE(decode(stored, back));
    TEST_ASSERT_NULL(back.find(1));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_empty_table);
    RUN_TEST(test_round_trip);
    RUN_TEST(test_full_table_round_trip);
    RUN_TEST(test_slots);
    RUN_TEST(test_name_is_cut_to_24_bytes);
    RUN_TEST(test_unreadable_data_is_refused_and_changes_nothing);
    RUN_TEST(test_unused_records_are_ignored);
    return UNITY_END();
}

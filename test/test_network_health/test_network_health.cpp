// Unit tests: what the display records of its own network outages.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_network_health.

#include <unity.h>

#include <cstdint>
#include <map>
#include <string>

#include "display/core/NetworkHealth.h"

using network_health::Record;
using network_health::Snapshot;

void setUp() {}
void tearDown() {}

void test_a_new_record_is_all_zero() {
    const Snapshot s = Record().snapshot();
    TEST_ASSERT_EQUAL_UINT32(0, s.drops);
    TEST_ASSERT_EQUAL_UINT8(0, s.dropReason);
    TEST_ASSERT_EQUAL_UINT32(0, s.probeFailures);
    TEST_ASSERT_EQUAL_INT32(0, s.probeError);
    TEST_ASSERT_EQUAL_UINT32(0, s.forcedReconnects);
    TEST_ASSERT_EQUAL_UINT32(0, s.outages);
    TEST_ASSERT_EQUAL_UINT32(0, s.outageAtS);
    TEST_ASSERT_EQUAL_UINT32(0, s.outageForS);
}

void test_station_drops_are_counted_with_the_last_reason() {
    Record record;
    record.stationDropped(200); // beacon timeout
    record.stationDropped(8);   // the station left, as when it is told to reconnect
    const Snapshot s = record.snapshot();
    TEST_ASSERT_EQUAL_UINT32(2, s.drops);
    TEST_ASSERT_EQUAL_UINT8(8, s.dropReason);
}

void test_probes_that_are_sent_record_nothing() {
    Record record;
    record.probeSent();
    record.probeSent();
    const Snapshot s = record.snapshot();
    TEST_ASSERT_EQUAL_UINT32(0, s.probeFailures);
    TEST_ASSERT_EQUAL_UINT32(0, s.outages);
}

// As on 2 January 2027: probes fail every 2 s for 14 s, then the station reconnects and a probe is sent.
void test_a_run_of_failed_probes_is_one_outage_with_its_start_and_length() {
    Record record;
    record.probeSent();
    for (uint32_t t = 140; t <= 154; t += 2)
        record.probeFailed(12, t, t == 140 ? 9000 : 3000, t == 140 ? 2000 : 500);
    record.reconnectForced();
    record.probeSent();
    const Snapshot s = record.snapshot();
    TEST_ASSERT_EQUAL_UINT32(8, s.probeFailures);
    TEST_ASSERT_EQUAL_INT32(12, s.probeError);
    TEST_ASSERT_EQUAL_UINT32(1, s.outages);
    TEST_ASSERT_EQUAL_UINT32(140, s.outageAtS);
    TEST_ASSERT_EQUAL_UINT32(14, s.outageForS);
    TEST_ASSERT_EQUAL_UINT32(9000, s.outageHeapFree); // as the run began, not as it went on
    TEST_ASSERT_EQUAL_UINT32(2000, s.outageHeapLargest);
    TEST_ASSERT_EQUAL_UINT32(1, s.forcedReconnects);
}

void test_a_single_failed_probe_is_an_outage_of_no_length() {
    Record record;
    record.probeFailed(118, 50, 30000, 8000);
    record.probeSent();
    const Snapshot s = record.snapshot();
    TEST_ASSERT_EQUAL_UINT32(1, s.outages);
    TEST_ASSERT_EQUAL_UINT32(50, s.outageAtS);
    TEST_ASSERT_EQUAL_UINT32(0, s.outageForS);
    TEST_ASSERT_EQUAL_INT32(118, s.probeError);
}

void test_a_second_run_replaces_the_first_and_the_counts_go_on() {
    Record record;
    record.probeFailed(12, 100, 9000, 2000);
    record.probeFailed(12, 102, 9000, 2000);
    record.probeSent();
    record.probeFailed(113, 300, 20000, 6000);
    record.probeFailed(113, 306, 1000, 100);
    const Snapshot s = record.snapshot();
    TEST_ASSERT_EQUAL_UINT32(2, s.outages);
    TEST_ASSERT_EQUAL_UINT32(4, s.probeFailures);
    TEST_ASSERT_EQUAL_UINT32(300, s.outageAtS);
    TEST_ASSERT_EQUAL_UINT32(6, s.outageForS);
    TEST_ASSERT_EQUAL_INT32(113, s.probeError);
    TEST_ASSERT_EQUAL_UINT32(20000, s.outageHeapFree);
}

// A probe that is sent ends the run but keeps what it recorded, so it can still be read afterwards.
void test_the_last_outage_stays_after_it_ends() {
    Record record;
    record.probeFailed(12, 100, 9000, 2000);
    record.probeFailed(12, 110, 9000, 2000);
    record.probeSent();
    record.probeSent();
    const Snapshot s = record.snapshot();
    TEST_ASSERT_EQUAL_UINT32(100, s.outageAtS);
    TEST_ASSERT_EQUAL_UINT32(10, s.outageForS);
}

void test_forced_reconnects_are_counted() {
    Record record;
    record.reconnectForced();
    record.reconnectForced();
    TEST_ASSERT_EQUAL_UINT32(2, record.snapshot().forcedReconnects);
}

// The names the message carries: the bridge and the spec go by them.
void test_a_snapshot_is_written_under_the_spec_names() {
    Record record;
    record.stationDropped(200);
    record.probeFailed(12, 140, 9000, 2000);
    record.probeFailed(12, 154, 3000, 500);
    record.reconnectForced();
    std::map<std::string, int64_t> out;
    network_health::write(record.snapshot(), out);
    const std::map<std::string, int64_t> expected = {
        {"drops", 1},   {"dropReason", 200}, {"probeFailures", 2}, {"probeError", 12},       {"forcedReconnects", 1},
        {"outages", 1}, {"outageAt", 140},   {"outageFor", 14},    {"outageHeapFree", 9000}, {"outageHeapLargest", 2000},
    };
    TEST_ASSERT_TRUE(out == expected);
}

void test_the_display_has_one_record() { TEST_ASSERT_EQUAL_PTR(&network_health::record(), &network_health::record()); }

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_a_new_record_is_all_zero);
    RUN_TEST(test_station_drops_are_counted_with_the_last_reason);
    RUN_TEST(test_probes_that_are_sent_record_nothing);
    RUN_TEST(test_a_run_of_failed_probes_is_one_outage_with_its_start_and_length);
    RUN_TEST(test_a_single_failed_probe_is_an_outage_of_no_length);
    RUN_TEST(test_a_second_run_replaces_the_first_and_the_counts_go_on);
    RUN_TEST(test_the_last_outage_stays_after_it_ends);
    RUN_TEST(test_forced_reconnects_are_counted);
    RUN_TEST(test_a_snapshot_is_written_under_the_spec_names);
    RUN_TEST(test_the_display_has_one_record);
    return UNITY_END();
}

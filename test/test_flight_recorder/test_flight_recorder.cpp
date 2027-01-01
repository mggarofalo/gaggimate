// Unit tests: the flight recorder's ring, trigger, size bounds, line format and record numbering, and when the
// controller's diagnostics are fresh enough to publish.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_flight_recorder.

#include <unity.h>

#include <cstring>
#include <string>
#include <vector>

#include "display/core/BoilerReport.h"
#include "display/core/FlightRecorder.h"

using namespace flight_recorder;
using boiler_report::Diagnostics;
using boiler_report::LatestDiagnostics;

namespace {

struct FakeSink : Sink {
    bool failBegin = false;
    size_t failWriteAfter = SIZE_MAX; // writes that succeed before one fails
    bool failSync = false;
    size_t dropWritesAfter = SIZE_MAX; // writes that are kept before the rest are lost without an error
    int begins = 0;
    int syncs = 0;
    int ends = 0;
    size_t writes = 0;
    std::string synced;   // what would survive a power cut
    std::string unsynced; // written since the last sync

    bool begin(RecordInfo &info) override {
        begins++;
        if (failBegin)
            return false;
        info.id = 7;
        info.offset = 8;
        return true;
    }
    bool write(const char *data, size_t length) override {
        if (writes >= failWriteAfter)
            return false;
        if (writes++ < dropWritesAfter)
            unsynced.append(data, length);
        return true;
    }
    size_t sync() override {
        syncs++;
        if (!failSync) {
            synced += unsynced;
            unsynced.clear();
        }
        return synced.size();
    }
    void end() override { ends++; }

    std::vector<std::string> rows() const { // the synced report lines, without the header
        std::vector<std::string> out;
        size_t start = 0;
        while (start < synced.size()) {
            const size_t stop = synced.find('\n', start);
            const std::string line = synced.substr(start, stop - start);
            if (!line.empty() && line[0] >= '0' && line[0] <= '9')
                out.push_back(line);
            start = stop + 1;
        }
        return out;
    }
};

Report report(uint32_t ms) {
    Report r;
    r.ms = ms;
    r.mode = 2;
    r.temperature = 100.0f;
    return r;
}

// A report from a controller that has tripped: it says so by the trip reason, or by the fault bit alone.
Report trippedReport(uint32_t ms, bool byReason) {
    Report r = report(ms);
    r.hasDiagnostics = true;
    r.diagnostics.tripReason = byReason ? 1 : 0;
    r.diagnostics.faults = byReason ? 0 : boiler_report::FAULT_OVER_TEMPERATURE;
    return r;
}

void addReports(Recorder &recorder, uint32_t from, size_t count) {
    for (size_t i = 0; i < count; i++)
        recorder.add(report(from + static_cast<uint32_t>(i)));
}

uint32_t firstMs(const std::string &row) { return static_cast<uint32_t>(strtoul(row.c_str(), nullptr, 10)); }

// Heap, not stack: a Recorder holds the whole ring.
Recorder *recorder = nullptr;
Writer *writer = nullptr;
FakeSink *sink = nullptr;

} // namespace

void setUp() {
    recorder = new Recorder();
    writer = new Writer();
    sink = new FakeSink();
}

void tearDown() {
    delete recorder;
    delete writer;
    delete sink;
}

// --- trigger ---

void test_only_the_thermal_error_starts_a_record() {
    TEST_ASSERT_TRUE(startsRecord(4));
    TEST_ASSERT_FALSE(startsRecord(0));
    TEST_ASSERT_FALSE(startsRecord(1));
    TEST_ASSERT_FALSE(startsRecord(3));
    TEST_ASSERT_FALSE(startsRecord(5));
    TEST_ASSERT_TRUE(startsRecord(100)); // the display's own finding: heating with the heater commanded off
}

void test_nothing_is_written_without_a_trip() {
    addReports(*recorder, 0, 100);
    writer->service(*recorder, *sink);
    TEST_ASSERT_EQUAL_INT(0, sink->begins);
    TEST_ASSERT_FALSE(recorder->recording());
}

void test_a_trip_writes_the_ring_and_syncs_in_one_service() {
    addReports(*recorder, 1000, 300);
    TEST_ASSERT_TRUE(recorder->trip(5000) == Trip::Started);
    writer->service(*recorder, *sink);
    TEST_ASSERT_EQUAL_INT(1, sink->begins);
    TEST_ASSERT_EQUAL_INT(1, sink->syncs);
    TEST_ASSERT_TRUE(sink->unsynced.empty());
    const auto rows = sink->rows();
    TEST_ASSERT_EQUAL_size_t(300, rows.size());
    TEST_ASSERT_EQUAL_UINT32(1000, firstMs(rows.front()));
    TEST_ASSERT_EQUAL_UINT32(1299, firstMs(rows.back()));
    TEST_ASSERT_TRUE(writer->isOpen());
}

void test_a_trip_writes_the_header_first() {
    addReports(*recorder, 0, 1);
    TEST_ASSERT_TRUE(recorder->trip(5) == Trip::Started);
    writer->service(*recorder, *sink);
    TEST_ASSERT_EQUAL_size_t(0, sink->synced.find("# gaggimate flight record v1\n"));
    TEST_ASSERT_NOT_EQUAL(std::string::npos, sink->synced.find("id=7 error=4 trip_ms=5 utc=unknown offset=8"));
}

// --- a trip that was latched before the display could see it ---

void test_a_trip_with_an_empty_ring_makes_no_record() {
    TEST_ASSERT_TRUE(recorder->trip(5) == Trip::NoHistory);
    writer->service(*recorder, *sink);
    TEST_ASSERT_EQUAL_INT(0, sink->begins);
    TEST_ASSERT_FALSE(recorder->recording());
}

// The display restarted while the controller stayed tripped: every report it has says so.
void test_a_ring_of_tripped_reports_makes_no_record() {
    for (uint32_t i = 0; i < 40; i++)
        recorder->add(trippedReport(i, i % 2 == 0)); // by the reason, or by the fault bit alone
    TEST_ASSERT_TRUE(recorder->trip(50) == Trip::NoHistory);
    writer->service(*recorder, *sink);
    TEST_ASSERT_EQUAL_INT(0, sink->begins);
    for (uint32_t i = 40; i < 60; i++)
        recorder->add(trippedReport(i, true));
    writer->service(*recorder, *sink); // and later reports do not start one
    TEST_ASSERT_EQUAL_INT(0, sink->begins);
}

void test_one_report_from_before_the_trip_is_enough() {
    Report healthy = report(0);
    healthy.hasDiagnostics = true;
    healthy.diagnostics.faults = 1 | 2; // failed reads and a sensor in error are not the trip
    recorder->add(healthy);
    for (uint32_t i = 1; i < 5; i++)
        recorder->add(trippedReport(i, true));
    TEST_ASSERT_TRUE(recorder->trip(9) == Trip::Started);
    writer->service(*recorder, *sink);
    TEST_ASSERT_EQUAL_size_t(5, sink->rows().size());
}

void test_history_that_has_left_the_ring_does_not_count() {
    addReports(*recorder, 0, 10);
    for (uint32_t i = 0; i < RING_REPORTS; i++)
        recorder->add(trippedReport(10 + i, true));
    TEST_ASSERT_TRUE(recorder->trip(1) == Trip::NoHistory);
}

void test_reports_without_diagnostics_count_as_history() { // stock controller firmware
    addReports(*recorder, 0, 3);
    TEST_ASSERT_TRUE(recorder->trip(1) == Trip::Started);
}

// --- the display's own finding: the boiler heating with the heater commanded off ---

// The finding comes 4 s after the trip of 2027-01-01, long after it in other cases: it is made from the reports in the
// ring, so it needs no report from before a trip, and the record says which error started it.
void test_uncommanded_heat_starts_a_record_whatever_the_ring_shows() {
    for (uint32_t i = 0; i < 40; i++)
        recorder->add(trippedReport(i, true));
    TEST_ASSERT_TRUE(recorder->trip(50) == Trip::NoHistory); // a trip alone would not
    TEST_ASSERT_TRUE(recorder->trip(60, UNCOMMANDED_HEAT) == Trip::Started);
    writer->service(*recorder, *sink);
    TEST_ASSERT_EQUAL_size_t(40, sink->rows().size());
    TEST_ASSERT_NOT_EQUAL(std::string::npos, sink->synced.find("id=7 error=100 trip_ms=60 "));
}

void test_uncommanded_heat_with_an_empty_ring_makes_no_record() {
    TEST_ASSERT_TRUE(recorder->trip(5, UNCOMMANDED_HEAT) == Trip::NoHistory);
}

void test_a_record_open_for_a_trip_continues_when_uncommanded_heat_is_found() {
    addReports(*recorder, 0, 10);
    TEST_ASSERT_TRUE(recorder->trip(20) == Trip::Started);
    TEST_ASSERT_TRUE(recorder->trip(30, UNCOMMANDED_HEAT) == Trip::AlreadyRecording);
    writer->service(*recorder, *sink);
    TEST_ASSERT_EQUAL_INT(1, sink->begins);
    TEST_ASSERT_NOT_EQUAL(std::string::npos, sink->synced.find(" error=4 trip_ms=20 "));
}

void test_what_shows_a_trip() {
    Diagnostics d;
    TEST_ASSERT_FALSE(boiler_report::showsTrip(d));
    d.faults = 1 | 2 | 8;
    TEST_ASSERT_FALSE(boiler_report::showsTrip(d));
    d.faults = 4;
    TEST_ASSERT_TRUE(boiler_report::showsTrip(d));
    d.faults = 0;
    for (uint8_t reason = 1; reason <= 3; reason++) { // over temperature, sensor fault, autotune abort
        d.tripReason = reason;
        TEST_ASSERT_TRUE(boiler_report::showsTrip(d));
    }
    Report stale = trippedReport(0, true);
    stale.hasDiagnostics = false; // the diagnostics of a report that carried none mean nothing
    TEST_ASSERT_TRUE(precedesTrip(stale));
    TEST_ASSERT_FALSE(precedesTrip(trippedReport(0, true)));
    TEST_ASSERT_FALSE(precedesTrip(trippedReport(0, false)));
}

void test_a_second_trip_while_recording_does_not_start_another_record() {
    addReports(*recorder, 0, 10);
    TEST_ASSERT_TRUE(recorder->trip(1) == Trip::Started);
    writer->service(*recorder, *sink);
    TEST_ASSERT_TRUE(recorder->trip(2) == Trip::AlreadyRecording);
    addReports(*recorder, 10, 5);
    writer->service(*recorder, *sink);
    TEST_ASSERT_EQUAL_INT(1, sink->begins);
    TEST_ASSERT_EQUAL_size_t(15, sink->rows().size());
}

// --- ring ---

void test_the_ring_keeps_the_newest_reports_oldest_first() {
    addReports(*recorder, 0, RING_REPORTS + 20);
    recorder->trip(1);
    writer->service(*recorder, *sink);
    const auto rows = sink->rows();
    TEST_ASSERT_EQUAL_size_t(RING_REPORTS, rows.size());
    TEST_ASSERT_EQUAL_UINT32(20, firstMs(rows.front()));
    TEST_ASSERT_EQUAL_UINT32(RING_REPORTS + 19, firstMs(rows.back()));
    for (size_t i = 1; i < rows.size(); i++)
        TEST_ASSERT_EQUAL_UINT32(firstMs(rows[i - 1]) + 1, firstMs(rows[i]));
}

void test_take_hands_out_each_report_once() {
    addReports(*recorder, 0, 40);
    recorder->trip(1);
    Report out[16];
    TEST_ASSERT_EQUAL_size_t(16, recorder->take(out, 16));
    TEST_ASSERT_EQUAL_UINT32(0, out[0].ms);
    TEST_ASSERT_EQUAL_size_t(16, recorder->take(out, 16));
    TEST_ASSERT_EQUAL_UINT32(16, out[0].ms);
    TEST_ASSERT_EQUAL_size_t(8, recorder->take(out, 16));
    TEST_ASSERT_EQUAL_UINT32(39, out[7].ms);
    TEST_ASSERT_EQUAL_size_t(0, recorder->take(out, 16));
}

void test_a_stalled_writer_loses_only_the_oldest_unwritten_reports() {
    addReports(*recorder, 0, 10);
    recorder->trip(1);
    addReports(*recorder, 10, RING_REPORTS + 50); // nobody is writing
    writer->service(*recorder, *sink);
    const auto rows = sink->rows();
    TEST_ASSERT_EQUAL_size_t(RING_REPORTS, rows.size());
    TEST_ASSERT_EQUAL_UINT32(10 + RING_REPORTS + 49, firstMs(rows.back()));
}

// --- bounds ---

void test_reports_after_the_trip_are_appended_and_synced_each_service() {
    addReports(*recorder, 0, 100);
    recorder->trip(1);
    writer->service(*recorder, *sink);
    for (int second = 0; second < 5; second++) {
        addReports(*recorder, 100 + second * 4, 4);
        writer->service(*recorder, *sink);
    }
    TEST_ASSERT_EQUAL_size_t(120, sink->rows().size());
    TEST_ASSERT_EQUAL_INT(6, sink->syncs);
    TEST_ASSERT_TRUE(sink->unsynced.empty());
}

void test_a_service_with_nothing_new_does_not_sync() {
    addReports(*recorder, 0, 10);
    recorder->trip(1);
    writer->service(*recorder, *sink);
    writer->service(*recorder, *sink);
    TEST_ASSERT_EQUAL_INT(1, sink->syncs);
}

void test_the_record_ends_after_the_post_trip_reports() {
    addReports(*recorder, 0, RING_REPORTS);
    recorder->trip(1);
    writer->service(*recorder, *sink);
    for (size_t i = 0; i < POST_TRIP_REPORTS + 400; i += 4) { // the error lasts well past the bound
        addReports(*recorder, static_cast<uint32_t>(RING_REPORTS + i), 4);
        writer->service(*recorder, *sink);
    }
    TEST_ASSERT_EQUAL_size_t(RING_REPORTS + POST_TRIP_REPORTS, sink->rows().size());
    TEST_ASSERT_EQUAL_INT(1, sink->ends);
    TEST_ASSERT_FALSE(recorder->recording());
    TEST_ASSERT_FALSE(writer->isOpen());
    TEST_ASSERT_TRUE(writer->bytesWritten() <= MAX_RECORD_BYTES);
}

void test_a_finished_record_lets_the_next_trip_start_a_new_one() {
    addReports(*recorder, 0, 1);
    recorder->trip(1);
    writer->service(*recorder, *sink);
    addReports(*recorder, 0, POST_TRIP_REPORTS);
    writer->service(*recorder, *sink);
    TEST_ASSERT_FALSE(recorder->recording());
    TEST_ASSERT_TRUE(recorder->trip(9) == Trip::Started);
    writer->service(*recorder, *sink);
    TEST_ASSERT_EQUAL_INT(2, sink->begins);
}

void test_a_record_never_passes_its_size_limit() {
    Report wide = report(4000000000u); // the longest line the format can produce
    wide.mode = 255;
    wide.temperature = wide.target = wide.pressure = wide.heaterPower = -5000.0f;
    wide.hasDiagnostics = true;
    wide.diagnostics.rawTemperature = wide.diagnostics.setpoint = wide.diagnostics.peakSinceTrip = -5000.0f;
    wide.diagnostics.heaterOnFraction = -5000.0f;
    wide.diagnostics.faults = wide.diagnostics.tripReason = 255;
    Report before = wide; // one report from before the trip, or there is no record
    before.diagnostics.faults = before.diagnostics.tripReason = 0;
    recorder->add(before);
    for (size_t i = 1; i < RING_REPORTS; i++)
        recorder->add(wide);
    TEST_ASSERT_TRUE(recorder->trip(1) == Trip::Started);
    writer->service(*recorder, *sink);
    for (size_t i = 0; i < POST_TRIP_REPORTS && recorder->recording(); i += 4) {
        for (int j = 0; j < 4; j++)
            recorder->add(wide);
        writer->service(*recorder, *sink);
    }
    TEST_ASSERT_EQUAL_INT(1, sink->ends);
    TEST_ASSERT_FALSE(recorder->recording());
    TEST_ASSERT_TRUE(sink->synced.size() <= MAX_RECORD_BYTES);
    TEST_ASSERT_TRUE(sink->synced.size() > MAX_RECORD_BYTES - MAX_LINE);
    TEST_ASSERT_TRUE(sink->rows().size() < RING_REPORTS + POST_TRIP_REPORTS);
    TEST_ASSERT_FALSE(writer->lostData()); // full, not failed
}

void test_worst_case_sizes() {
    TEST_ASSERT_TRUE(sizeof(Report) <= 48); // the ring is RING_REPORTS of these: 22.5 KiB of the display's heap
    TEST_ASSERT_TRUE(enoughSpace(MIN_FREE_BYTES));
    TEST_ASSERT_FALSE(enoughSpace(MIN_FREE_BYTES - 1));
    TEST_ASSERT_FALSE(enoughSpace(100 * 1024));
    TEST_ASSERT_TRUE(MIN_FREE_BYTES > MAX_RECORD_BYTES);
}

// --- storage trouble ---

void test_a_record_that_cannot_be_created_is_abandoned() {
    addReports(*recorder, 0, 10);
    recorder->trip(1);
    sink->failBegin = true;
    writer->service(*recorder, *sink);
    TEST_ASSERT_FALSE(recorder->recording());
    TEST_ASSERT_EQUAL_size_t(0, sink->writes);
    addReports(*recorder, 10, 10);
    writer->service(*recorder, *sink); // no retry until the next trip
    TEST_ASSERT_EQUAL_INT(1, sink->begins);
}

void test_a_failed_write_closes_the_record() {
    addReports(*recorder, 0, 50);
    recorder->trip(1);
    sink->failWriteAfter = 21; // the header and 20 lines
    writer->service(*recorder, *sink);
    TEST_ASSERT_EQUAL_INT(1, sink->ends);
    TEST_ASSERT_FALSE(recorder->recording());
    TEST_ASSERT_EQUAL_size_t(20, sink->rows().size()); // what was written is still synced
    TEST_ASSERT_TRUE(writer->lostData());
    addReports(*recorder, 50, 10);
    writer->service(*recorder, *sink);
    TEST_ASSERT_EQUAL_size_t(21, sink->writes);
}

void test_a_failed_sync_closes_the_record() {
    addReports(*recorder, 0, 5);
    recorder->trip(1);
    sink->failSync = true; // nothing reaches storage
    writer->service(*recorder, *sink);
    TEST_ASSERT_EQUAL_INT(1, sink->ends);
    TEST_ASSERT_FALSE(recorder->recording());
    TEST_ASSERT_TRUE(writer->lostData());
    TEST_ASSERT_EQUAL_size_t(0, writer->bytesStored());
    TEST_ASSERT_TRUE(writer->bytesWritten() > 0);
}

void test_a_sync_that_fails_later_keeps_what_was_stored() {
    addReports(*recorder, 0, 5);
    recorder->trip(1);
    writer->service(*recorder, *sink);
    const size_t stored = sink->synced.size();
    TEST_ASSERT_FALSE(writer->lostData());
    sink->failSync = true;
    addReports(*recorder, 5, 4);
    writer->service(*recorder, *sink);
    TEST_ASSERT_EQUAL_INT(1, sink->ends);
    TEST_ASSERT_TRUE(writer->lostData());
    TEST_ASSERT_EQUAL_size_t(stored, writer->bytesStored());
    TEST_ASSERT_TRUE(writer->bytesWritten() > stored);
    addReports(*recorder, 9, 4);
    writer->service(*recorder, *sink); // nothing more goes to it
    TEST_ASSERT_EQUAL_INT(2, sink->syncs);
}

// A write the filesystem accepts into a buffer and then cannot place: no call reports it, only the size does.
void test_a_write_lost_without_an_error_is_caught_at_the_sync() {
    addReports(*recorder, 0, 50);
    recorder->trip(1);
    sink->dropWritesAfter = 21; // the header and 20 lines are kept
    writer->service(*recorder, *sink);
    TEST_ASSERT_EQUAL_INT(1, sink->ends);
    TEST_ASSERT_FALSE(recorder->recording());
    TEST_ASSERT_TRUE(writer->lostData());
    TEST_ASSERT_EQUAL_size_t(sink->synced.size(), writer->bytesStored());
    TEST_ASSERT_EQUAL_size_t(20, sink->rows().size());
    TEST_ASSERT_TRUE(writer->bytesWritten() > writer->bytesStored());
}

void test_a_complete_record_lost_nothing() {
    addReports(*recorder, 0, 5);
    recorder->trip(1);
    writer->service(*recorder, *sink);
    addReports(*recorder, 5, POST_TRIP_REPORTS);
    writer->service(*recorder, *sink);
    TEST_ASSERT_EQUAL_INT(1, sink->ends);
    TEST_ASSERT_FALSE(writer->lostData());
    TEST_ASSERT_EQUAL_size_t(sink->synced.size(), writer->bytesWritten());
    TEST_ASSERT_EQUAL_size_t(sink->synced.size(), writer->bytesStored());
}

// --- format ---

void test_line_with_diagnostics() {
    Report r;
    r.ms = 123456;
    r.mode = 2;
    r.temperature = 162.1f;
    r.target = 130.0f;
    r.pressure = 7.3f;
    r.heaterPower = 0.0f;
    r.hasDiagnostics = true;
    r.diagnostics.rawTemperature = 170.1f;
    r.diagnostics.setpoint = 138.0f;
    r.diagnostics.heaterOnFraction = 0.0f;
    r.diagnostics.faults = 4;
    r.diagnostics.tripReason = 1;
    r.diagnostics.peakSinceTrip = 171.5f;
    char line[MAX_LINE];
    const size_t n = formatLine(r, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("123456,2,162.1,130.0,7.30,0.0,170.1,138.0,0.00,4,1,171.5,0,0,,,0\n", line);
    TEST_ASSERT_EQUAL_size_t(strlen(line), n);
}

// The steam switch on in standby with the heater commanded off, as on 2027-01-01: what the display adds to a line.
void test_line_carries_the_switches_the_pump_the_valve_command_and_the_alarm() {
    Report r;
    r.ms = 500;
    r.temperature = 80.0f;
    r.pumpPower = 43;
    r.valveOpen = true;
    r.brewSwitch = boiler_report::SwitchInput::Off;
    r.steamSwitch = boiler_report::SwitchInput::On;
    r.alarm = 1;
    char line[MAX_LINE];
    formatLine(r, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("500,0,80.0,0.0,0.00,0.0,,,,,,,43,1,0,1,1\n", line);
    // Acknowledged with no reading of the boiler to check: said in every line from then on.
    r.alarm = 2;
    formatLine(r, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("500,0,80.0,0.0,0.00,0.0,,,,,,,43,1,0,1,2\n", line);
}

void test_a_power_is_kept_as_a_whole_percent() {
    using boiler_report::wholePercent;
    TEST_ASSERT_EQUAL_UINT8(0, wholePercent(0.0f));
    TEST_ASSERT_EQUAL_UINT8(0, wholePercent(0.4f));
    TEST_ASSERT_EQUAL_UINT8(1, wholePercent(0.5f));
    TEST_ASSERT_EQUAL_UINT8(43, wholePercent(42.5f));
    TEST_ASSERT_EQUAL_UINT8(100, wholePercent(100.0f));
    TEST_ASSERT_EQUAL_UINT8(100, wholePercent(3.0e38f));
    TEST_ASSERT_EQUAL_UINT8(0, wholePercent(-5.0f));
    TEST_ASSERT_EQUAL_UINT8(0, wholePercent(std::nanf("")));
    TEST_ASSERT_EQUAL_UINT8(100, wholePercent(std::numeric_limits<float>::infinity()));
    TEST_ASSERT_EQUAL_UINT8(0, wholePercent(-std::numeric_limits<float>::infinity()));
}

void test_line_without_diagnostics_has_six_empty_columns() {
    Report r;
    r.ms = 10;
    r.mode = 1;
    r.temperature = 93.0f;
    r.target = 93.0f;
    r.pressure = 9.0f;
    r.heaterPower = 12.5f;
    r.diagnostics.rawTemperature = 55.0f; // must not leak into the line
    char line[MAX_LINE];
    formatLine(r, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("10,1,93.0,93.0,9.00,12.5,,,,,,,0,0,,,0\n", line);
}

void test_every_line_has_as_many_columns_as_the_header() {
    size_t columns = 1;
    for (const char *c = COLUMNS; *c; c++)
        columns += *c == ',';
    TEST_ASSERT_EQUAL_size_t(17, columns);
    char line[MAX_LINE];
    Report r;
    for (const bool has : {false, true}) {
        r.hasDiagnostics = has;
        r.brewSwitch = r.steamSwitch = has ? boiler_report::SwitchInput::On : boiler_report::SwitchInput::Unknown;
        formatLine(r, line, sizeof(line));
        size_t commas = 0;
        for (const char *c = line; *c; c++)
            commas += *c == ',';
        TEST_ASSERT_EQUAL_size_t(columns - 1, commas);
    }
}

void test_a_line_stays_short_whatever_the_values() {
    Report r;
    r.ms = 4294967295u;
    r.mode = 255;
    r.temperature = 3.0e38f;
    r.target = -3.0e38f;
    r.pressure = std::nanf("");
    r.heaterPower = std::numeric_limits<float>::infinity();
    r.hasDiagnostics = true;
    r.diagnostics.rawTemperature = r.diagnostics.setpoint = r.diagnostics.peakSinceTrip = -3.0e38f;
    r.diagnostics.heaterOnFraction = -3.0e38f;
    r.diagnostics.faults = r.diagnostics.tripReason = 255;
    r.pumpPower = 255;
    r.valveOpen = true;
    r.alarm = 255;
    r.brewSwitch = r.steamSwitch = boiler_report::SwitchInput::On;
    char line[MAX_LINE];
    const size_t n = formatLine(r, line, sizeof(line));
    TEST_ASSERT_TRUE(n < MAX_LINE - 1);
    TEST_ASSERT_EQUAL_CHAR('\n', line[n - 1]);
}

void test_header() {
    RecordInfo info;
    info.id = 3;
    info.error = 4;
    info.tripMs = 123456;
    info.offset = 8;
    info.firmware = "v1.10.0-fork6";
    char header[MAX_HEADER];
    const size_t n = formatHeader(info, header, sizeof(header));
    const std::string text(header, n);
    TEST_ASSERT_EQUAL_size_t(0, text.find("# gaggimate flight record v1\n"));
    TEST_ASSERT_TRUE(n < MAX_HEADER - 1); // not cut short
    TEST_ASSERT_NOT_EQUAL(std::string::npos,
                          text.find("# id=3 error=4 trip_ms=123456 utc=unknown offset=8 firmware=v1.10.0-fork6\n"));
    const std::string last = std::string(COLUMNS) + "\n";
    TEST_ASSERT_EQUAL_size_t(text.size() - last.size(), text.rfind(last));
}

// --- record numbers ---

void test_record_ids_are_plain_positive_numbers() {
    uint32_t id = 0;
    TEST_ASSERT_TRUE(parseId("1", &id));
    TEST_ASSERT_EQUAL_UINT32(1, id);
    TEST_ASSERT_TRUE(parseId("123456789", &id));
    TEST_ASSERT_EQUAL_UINT32(123456789, id);
    for (const char *bad : {"", "0", "01", "-1", "1.csv", "../1", "1 ", "abc", "1234567890", "1/2"})
        TEST_ASSERT_FALSE_MESSAGE(parseId(bad, &id), bad);
}

void test_file_names() {
    uint32_t id = 0;
    TEST_ASSERT_EQUAL_STRING("12.csv", fileName(12).c_str());
    TEST_ASSERT_TRUE(parseFileName("12.csv", &id));
    TEST_ASSERT_EQUAL_UINT32(12, id);
    for (const char *bad : {"12", ".csv", "12.txt", "a.csv", "12.csv.tmp", "0.csv"})
        TEST_ASSERT_FALSE_MESSAGE(parseFileName(bad, &id), bad);
}

void test_the_next_record_is_one_above_the_highest() {
    TEST_ASSERT_EQUAL_UINT32(1, nextId({}));
    TEST_ASSERT_EQUAL_UINT32(5, nextId({1, 2, 3, 4}));
    TEST_ASSERT_EQUAL_UINT32(10, nextId({9, 3}));
}

void test_the_oldest_records_are_the_surplus() {
    TEST_ASSERT_TRUE(surplus({}).empty());
    TEST_ASSERT_TRUE(surplus({4, 2, 3, 1}).empty());
    const auto one = surplus({5, 1, 4, 2, 3});
    TEST_ASSERT_EQUAL_size_t(1, one.size());
    TEST_ASSERT_EQUAL_UINT32(1, one[0]);
    const auto three = surplus({10, 9, 8, 7, 6, 5, 4});
    TEST_ASSERT_EQUAL_size_t(3, three.size());
    TEST_ASSERT_EQUAL_UINT32(4, three[0]);
    TEST_ASSERT_EQUAL_UINT32(6, three[2]);
}

// The firmware released before the columns after `peak` were added keeps a file only when its first bytes are this
// line exactly, and deletes every other file with a record's name when it starts. So a display rolled back to it
// would delete records whose first line said anything else: the ones that explain why it was rolled back.
static bool releasedFirmwareKeeps(const std::string &file) {
    static const char RELEASED_FORMAT_LINE[] = "# gaggimate flight record v1\n";
    return file.compare(0, sizeof(RELEASED_FORMAT_LINE) - 1, RELEASED_FORMAT_LINE) == 0;
}

void test_a_record_survives_a_rollback_to_the_released_firmware() {
    addReports(*recorder, 0, 3);
    TEST_ASSERT_TRUE(recorder->trip(5) == Trip::Started);
    writer->service(*recorder, *sink);
    TEST_ASSERT_TRUE(releasedFirmwareKeeps(sink->synced));
    // What that firmware's records held is where it was: the new columns come after `peak`, and are named.
    const std::string columns(COLUMNS);
    TEST_ASSERT_EQUAL_size_t(0, columns.find("t_ms,mode,temp,target,pressure,heater_power,raw_temp,setpoint,heater_on,faults,"
                                             "trip_reason,peak,"));
    TEST_ASSERT_TRUE(columns.size() > std::strlen("t_ms,mode,temp,target,pressure,heater_power,raw_temp,setpoint,heater_on,"
                                                  "faults,trip_reason,peak,"));
}

// --- files that hold no record ---

void test_a_file_holds_a_record_when_it_starts_with_the_format_line() {
    RecordInfo info;
    char header[MAX_HEADER];
    const size_t length = formatHeader(info, header, sizeof(header));
    TEST_ASSERT_TRUE(holdsRecord(header, length));
    TEST_ASSERT_TRUE(holdsRecord(header, sizeof(FORMAT_LINE) - 1));
    TEST_ASSERT_FALSE(holdsRecord(header, sizeof(FORMAT_LINE) - 2)); // cut short
    // A record of a later format version is still a record, so a firmware can be rolled back to this one without
    // losing records; a version that is not a number is not one.
    const char v2[] = "# gaggimate flight record v2\n# id=10 error=4\n";
    TEST_ASSERT_TRUE(holdsRecord(v2, sizeof(v2) - 1));
    const char v12[] = "# gaggimate flight record v12\n";
    TEST_ASSERT_TRUE(holdsRecord(v12, sizeof(v12) - 1));
    const char none[] = "# gaggimate flight record v\n";
    TEST_ASSERT_FALSE(holdsRecord(none, sizeof(none) - 1));
    const char word[] = "# gaggimate flight record vX\n";
    TEST_ASSERT_FALSE(holdsRecord(word, sizeof(word) - 1));
    TEST_ASSERT_FALSE(holdsRecord("", 0));                           // created at a trip, never synced
    const char other[] = "t_ms,mode,temp,target,pressure,heater_power\n1,2,3,4,5,6\n";
    TEST_ASSERT_FALSE(holdsRecord(other, sizeof(other) - 1));
}

// The bench, 2026-12-31: a reset 0.61 s after the trip left an empty 5.csv, and the next start deleted record 1.
void test_an_empty_file_is_deleted_and_pushes_out_no_record() {
    const auto plan = housekeeping({{1, true}, {2, true}, {3, true}, {4, true}, {5, false}});
    TEST_ASSERT_EQUAL_size_t(1, plan.remove.size());
    TEST_ASSERT_EQUAL_UINT32(5, plan.remove[0]);
    TEST_ASSERT_EQUAL_UINT32(5, plan.nextId); // the number is free again
}

void test_housekeeping_prunes_only_among_records() {
    auto plan = housekeeping({{1, true}, {2, true}, {3, true}, {4, true}, {5, true}});
    TEST_ASSERT_EQUAL_size_t(1, plan.remove.size());
    TEST_ASSERT_EQUAL_UINT32(1, plan.remove[0]);
    TEST_ASSERT_EQUAL_UINT32(6, plan.nextId);

    plan = housekeeping({{7, false}, {3, true}, {9, false}, {8, true}}); // any order, several without a record
    TEST_ASSERT_EQUAL_size_t(2, plan.remove.size());
    TEST_ASSERT_EQUAL_UINT32(7, plan.remove[0]);
    TEST_ASSERT_EQUAL_UINT32(9, plan.remove[1]);
    TEST_ASSERT_EQUAL_UINT32(9, plan.nextId);

    plan = housekeeping({{2, true}, {3, true}, {4, true}, {5, true}, {6, true}, {7, false}});
    TEST_ASSERT_EQUAL_size_t(2, plan.remove.size()); // the empty file, then the one record too many
    TEST_ASSERT_EQUAL_UINT32(7, plan.remove[0]);
    TEST_ASSERT_EQUAL_UINT32(2, plan.remove[1]);
    TEST_ASSERT_EQUAL_UINT32(7, plan.nextId);

    plan = housekeeping({});
    TEST_ASSERT_TRUE(plan.remove.empty());
    TEST_ASSERT_EQUAL_UINT32(1, plan.nextId);
}

// --- diagnostics for the web socket ---

void test_no_diagnostics_before_any_report() {
    LatestDiagnostics latest;
    Diagnostics out;
    TEST_ASSERT_FALSE(latest.get(0, &out));
}

void test_fresh_diagnostics_are_returned_unchanged() {
    LatestDiagnostics latest;
    Diagnostics in;
    in.rawTemperature = 101.2f;
    in.setpoint = 101.0f;
    in.heaterOnFraction = 0.25f;
    in.faults = 4;
    in.tripReason = 1;
    in.peakSinceTrip = 171.5f;
    latest.set(true, in, 1000);
    Diagnostics out;
    TEST_ASSERT_TRUE(latest.get(1250, &out));
    TEST_ASSERT_EQUAL_FLOAT(101.2f, out.rawTemperature);
    TEST_ASSERT_EQUAL_FLOAT(101.0f, out.setpoint);
    TEST_ASSERT_EQUAL_FLOAT(0.25f, out.heaterOnFraction);
    TEST_ASSERT_EQUAL_UINT8(4, out.faults);
    TEST_ASSERT_EQUAL_UINT8(1, out.tripReason);
    TEST_ASSERT_EQUAL_FLOAT(171.5f, out.peakSinceTrip);
}

void test_a_report_without_diagnostics_clears_them() {
    LatestDiagnostics latest;
    Diagnostics out;
    latest.set(true, Diagnostics(), 1000);
    latest.set(false, Diagnostics(), 1250); // a stock controller took over
    TEST_ASSERT_FALSE(latest.get(1300, &out));
}

void test_stale_diagnostics_are_not_published() {
    LatestDiagnostics latest;
    Diagnostics out;
    latest.set(true, Diagnostics(), 1000);
    TEST_ASSERT_TRUE(latest.get(1000 + boiler_report::DIAGNOSTICS_MAX_AGE_MS, &out));
    TEST_ASSERT_FALSE(latest.get(1001 + boiler_report::DIAGNOSTICS_MAX_AGE_MS, &out));
}

void test_freshness_survives_the_uptime_counter_wrapping() {
    LatestDiagnostics latest;
    Diagnostics out;
    latest.set(true, Diagnostics(), 4294967000u);
    TEST_ASSERT_TRUE(latest.get(200, &out)); // 496 ms later
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_only_the_thermal_error_starts_a_record);
    RUN_TEST(test_nothing_is_written_without_a_trip);
    RUN_TEST(test_a_trip_writes_the_ring_and_syncs_in_one_service);
    RUN_TEST(test_a_trip_writes_the_header_first);
    RUN_TEST(test_a_trip_with_an_empty_ring_makes_no_record);
    RUN_TEST(test_a_ring_of_tripped_reports_makes_no_record);
    RUN_TEST(test_one_report_from_before_the_trip_is_enough);
    RUN_TEST(test_history_that_has_left_the_ring_does_not_count);
    RUN_TEST(test_reports_without_diagnostics_count_as_history);
    RUN_TEST(test_uncommanded_heat_starts_a_record_whatever_the_ring_shows);
    RUN_TEST(test_uncommanded_heat_with_an_empty_ring_makes_no_record);
    RUN_TEST(test_a_record_open_for_a_trip_continues_when_uncommanded_heat_is_found);
    RUN_TEST(test_what_shows_a_trip);
    RUN_TEST(test_a_second_trip_while_recording_does_not_start_another_record);
    RUN_TEST(test_the_ring_keeps_the_newest_reports_oldest_first);
    RUN_TEST(test_take_hands_out_each_report_once);
    RUN_TEST(test_a_stalled_writer_loses_only_the_oldest_unwritten_reports);
    RUN_TEST(test_reports_after_the_trip_are_appended_and_synced_each_service);
    RUN_TEST(test_a_service_with_nothing_new_does_not_sync);
    RUN_TEST(test_the_record_ends_after_the_post_trip_reports);
    RUN_TEST(test_a_finished_record_lets_the_next_trip_start_a_new_one);
    RUN_TEST(test_a_record_never_passes_its_size_limit);
    RUN_TEST(test_worst_case_sizes);
    RUN_TEST(test_a_record_that_cannot_be_created_is_abandoned);
    RUN_TEST(test_a_failed_write_closes_the_record);
    RUN_TEST(test_a_failed_sync_closes_the_record);
    RUN_TEST(test_a_sync_that_fails_later_keeps_what_was_stored);
    RUN_TEST(test_a_write_lost_without_an_error_is_caught_at_the_sync);
    RUN_TEST(test_a_complete_record_lost_nothing);
    RUN_TEST(test_line_with_diagnostics);
    RUN_TEST(test_line_carries_the_switches_the_pump_the_valve_command_and_the_alarm);
    RUN_TEST(test_a_power_is_kept_as_a_whole_percent);
    RUN_TEST(test_line_without_diagnostics_has_six_empty_columns);
    RUN_TEST(test_every_line_has_as_many_columns_as_the_header);
    RUN_TEST(test_a_line_stays_short_whatever_the_values);
    RUN_TEST(test_header);
    RUN_TEST(test_record_ids_are_plain_positive_numbers);
    RUN_TEST(test_file_names);
    RUN_TEST(test_the_next_record_is_one_above_the_highest);
    RUN_TEST(test_the_oldest_records_are_the_surplus);
    RUN_TEST(test_a_record_survives_a_rollback_to_the_released_firmware);
    RUN_TEST(test_a_file_holds_a_record_when_it_starts_with_the_format_line);
    RUN_TEST(test_an_empty_file_is_deleted_and_pushes_out_no_record);
    RUN_TEST(test_housekeeping_prunes_only_among_records);
    RUN_TEST(test_no_diagnostics_before_any_report);
    RUN_TEST(test_fresh_diagnostics_are_returned_unchanged);
    RUN_TEST(test_a_report_without_diagnostics_clears_them);
    RUN_TEST(test_stale_diagnostics_are_not_published);
    RUN_TEST(test_freshness_survives_the_uptime_counter_wrapping);
    return UNITY_END();
}

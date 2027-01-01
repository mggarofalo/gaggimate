#ifndef FLIGHTRECORDER_H
#define FLIGHTRECORDER_H

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <display/core/BoilerReport.h>
#include <mutex>
#include <string>
#include <vector>

// The flight recorder's rules (openspec/specs/flight-recorder): the display keeps the recent sensor reports in memory,
// and when the controller reports a thermal error, or the display finds the boiler heating with the heater commanded
// off, it writes them to storage at once and appends what follows, within fixed bounds. Storage is behind Sink, so
// everything here is unit-tested on the host (test/test_flight_recorder). No Arduino types. BoilerTelemetryPlugin
// supplies the reports, the task and the filesystem.
namespace flight_recorder {

using boiler_report::Report;

constexpr size_t RING_REPORTS = 480;           // kept in memory: 120 s at the controller's four reports a second
constexpr size_t POST_TRIP_REPORTS = 720;      // appended after the trip: 180 s
constexpr size_t MAX_RECORD_BYTES = 96 * 1024; // a record never grows past this
constexpr size_t KEEP_RECORDS = 4;             // older records are deleted once a new one is complete
constexpr size_t MIN_FREE_BYTES = 160 * 1024;  // no record is started with less free space than this
constexpr int THERMAL_ERROR = 4;               // ERROR_CODE_RUNAWAY, the controller's thermal error
constexpr int UNCOMMANDED_HEAT = 100;          // the display's own finding (uncommanded_heat::ERROR_CODE)
constexpr size_t MAX_LINE = 144;               // longest line formatLine() writes, with its newline
constexpr size_t MAX_HEADER = 1024;            // longest header formatHeader() writes
// How every record starts. The number is for a change a reader of the earlier layout would misread: a column removed,
// moved or given another meaning. A new column goes at the end of the line and into COLUMNS, and keeps the number:
// the firmware released before the five columns after `peak` were added deletes, when it starts, every record whose
// first line is not exactly the v1 line, so a display rolled back to it would lose the records it was rolled back for.
constexpr char FORMAT_PREFIX[] = "# gaggimate flight record v";
constexpr char FORMAT_LINE[] = "# gaggimate flight record v1\n";
constexpr char COLUMNS[] = "t_ms,mode,temp,target,pressure,heater_power,raw_temp,setpoint,heater_on,faults,trip_reason,peak,"
                           "pump_power,valve_cmd,brew_sw,steam_sw,alarm";

// The two errors that start a record.
inline bool startsRecord(int errorCode) { return errorCode == THERMAL_ERROR || errorCode == UNCOMMANDED_HEAT; }
inline bool enoughSpace(size_t freeBytes) { return freeBytes >= MIN_FREE_BYTES; }

// A report from before the controller tripped. Without diagnostics a report cannot say, so it counts.
inline bool precedesTrip(const Report &report) { return !report.hasDiagnostics || !boiler_report::showsTrip(report.diagnostics); }

// What Recorder::trip() did with a thermal error.
enum class Trip {
    Started,          // a record of the whole ring
    AlreadyRecording, // the open record continues
    NoHistory,        // no report in the ring precedes the trip: no record
};

// Holds the ring and what is still to be written. add() and trip() are called by the task that receives sensor
// reports; take(), drained() and finish() by the task that writes. One lock covers both.
class Recorder {
  public:
    // Every sensor report, error or not.
    void add(const Report &report) {
        std::lock_guard<std::mutex> lock(mutex);
        ring[(head + count) % RING_REPORTS] = report;
        if (count < RING_REPORTS)
            count++;
        else
            head = (head + 1) % RING_REPORTS;
        if (recording_ && postLeft > 0) {
            postLeft--;
            // A writer stalled for longer than the ring is long loses the oldest unwritten reports.
            pending = std::min(pending + 1, RING_REPORTS);
        }
    }

    // `error` was raised. Starts a record holding the whole ring, unless one is open or, for a thermal error, the
    // ring holds nothing from before the trip. That last case is a trip that was latched before this display could see
    // it: the controller stays tripped while the display restarts, and a record of each restart would push out the
    // record of the trip itself. The display's own finding is made from the reports in the ring, so it always has
    // its history.
    Trip trip(uint32_t nowMs, int error = THERMAL_ERROR) {
        std::lock_guard<std::mutex> lock(mutex);
        if (recording_)
            return Trip::AlreadyRecording;
        bool history = error != THERMAL_ERROR && count > 0;
        for (size_t i = 0; i < count && !history; i++)
            history = precedesTrip(ring[(head + i) % RING_REPORTS]);
        if (!history)
            return Trip::NoHistory;
        recording_ = true;
        pending = count;
        postLeft = POST_TRIP_REPORTS;
        tripMs_ = nowMs;
        error_ = error;
        return Trip::Started;
    }

    bool recording() const {
        std::lock_guard<std::mutex> lock(mutex);
        return recording_;
    }

    uint32_t tripMs() const {
        std::lock_guard<std::mutex> lock(mutex);
        return tripMs_;
    }

    // The error that started the open record, or the last one.
    int error() const {
        std::lock_guard<std::mutex> lock(mutex);
        return error_;
    }

    // Moves up to `max` unwritten reports to `out`, oldest first.
    size_t take(Report *out, size_t max) {
        std::lock_guard<std::mutex> lock(mutex);
        if (!recording_)
            return 0;
        const size_t n = std::min(pending, max);
        const size_t first = (head + count - pending) % RING_REPORTS;
        for (size_t i = 0; i < n; i++)
            out[i] = ring[(first + i) % RING_REPORTS];
        pending -= n;
        return n;
    }

    // The record is complete: everything is written and no more reports will be added to it.
    bool drained() const {
        std::lock_guard<std::mutex> lock(mutex);
        return recording_ && pending == 0 && postLeft == 0;
    }

    // Ends the record, complete or not. The ring keeps filling; the next trip starts a new record.
    void finish() {
        std::lock_guard<std::mutex> lock(mutex);
        recording_ = false;
        pending = 0;
        postLeft = 0;
    }

  private:
    mutable std::mutex mutex;
    std::array<Report, RING_REPORTS> ring{};
    size_t head = 0;  // index of the oldest report
    size_t count = 0; // reports in the ring
    size_t pending = 0;
    size_t postLeft = 0;
    uint32_t tripMs_ = 0;
    int error_ = THERMAL_ERROR;
    bool recording_ = false;
};

namespace detail {
// Keeps a line short whatever the controller sent; a value that is not a number prints as "nan" or "inf".
inline double bounded(float value) {
    return std::isfinite(value) ? std::fmin(std::fmax(static_cast<double>(value), -9999.0), 9999.0) : static_cast<double>(value);
}
inline size_t written(int n, size_t size) { return n < 0 ? 0 : std::min(static_cast<size_t>(n), size - 1); }
inline const char *text(boiler_report::SwitchInput input) {
    return input == boiler_report::SwitchInput::Unknown ? "" : input == boiler_report::SwitchInput::On ? "1" : "0";
}
} // namespace detail

// One report as a line of the record, with its newline. Returns the length; `size` should be MAX_LINE.
inline size_t formatLine(const Report &r, char *out, size_t size) {
    using detail::bounded;
    size_t n = detail::written(snprintf(out, size, "%lu,%u,%.1f,%.1f,%.2f,%.1f,", static_cast<unsigned long>(r.ms),
                                        static_cast<unsigned>(r.mode), bounded(r.temperature), bounded(r.target),
                                        bounded(r.pressure), bounded(r.heaterPower)),
                               size);
    if (r.hasDiagnostics) {
        const auto &d = r.diagnostics;
        n += detail::written(snprintf(out + n, size - n, "%.1f,%.1f,%.2f,%u,%u,%.1f", bounded(d.rawTemperature),
                                      bounded(d.setpoint), bounded(d.heaterOnFraction), static_cast<unsigned>(d.faults),
                                      static_cast<unsigned>(d.tripReason), bounded(d.peakSinceTrip)),
                             size - n);
    } else {
        n += detail::written(snprintf(out + n, size - n, ",,,,,"), size - n);
    }
    // What the display itself knows. A switch the controller has not reported yet is an empty column.
    n += detail::written(snprintf(out + n, size - n, ",%u,%u,%s,%s,%u\n", static_cast<unsigned>(r.pumpPower),
                                  static_cast<unsigned>(r.valveOpen), detail::text(r.brewSwitch), detail::text(r.steamSwitch),
                                  static_cast<unsigned>(r.uncommandedHeat)),
                         size - n);
    return n;
}

// What the lines at the top of a record say. The writer knows the error and the trip time; the sink fills the rest.
struct RecordInfo {
    uint32_t id = 0;
    int error = 0;
    uint32_t tripMs = 0;         // display uptime at the trip
    std::string utc = "unknown"; // ISO 8601 when the display's clock is set
    int offset = 0;              // the sensor offset: temp = raw - offset
    std::string firmware = "unknown";
};

inline size_t formatHeader(const RecordInfo &info, char *out, size_t size) {
    return detail::written(snprintf(out, size,
                                    "%s"
                                    "# id=%lu error=%d trip_ms=%lu utc=%s offset=%d firmware=%s\n"
                                    "# temp and target are as displayed; raw_temp, setpoint and peak are the controller's "
                                    "own values (displayed + offset)\n"
                                    "# heater_power and heater_on are what the controller commanded and valve_cmd what "
                                    "the display commanded: nothing measures the heater or the valve. brew_sw and steam_sw "
                                    "are empty until the controller reports the switch\n"
                                    "# error: 4 the controller's thermal error, 100 the display found the boiler heating "
                                    "with the heater commanded off (alarm is 1 while that finding is latched)\n"
                                    "%s\n",
                                    FORMAT_LINE, static_cast<unsigned long>(info.id), info.error,
                                    static_cast<unsigned long>(info.tripMs), info.utc.c_str(), info.offset, info.firmware.c_str(),
                                    COLUMNS),
                           size);
}

// Where a record goes. Any call may fail; the writer then abandons the record.
struct Sink {
    virtual ~Sink() = default;
    // Creates the record and fills in what the header needs (id, utc, offset, firmware). Must not do anything slow.
    virtual bool begin(RecordInfo &info) = 0;
    virtual bool write(const char *data, size_t length) = 0;
    // Makes what was written survive a power cut and returns how many bytes of the record storage then holds. The
    // writer ends the record when that is not every byte it wrote: the only sign of a write or sync that failed
    // without saying so.
    virtual size_t sync() = 0;
    virtual void end() = 0;
};

// Moves what the recorder has pending into the sink. Call service() when a trip is marked and then about once a
// second; each call writes everything pending and syncs once.
class Writer {
  public:
    void service(Recorder &recorder, Sink &sink) {
        if (!recorder.recording())
            return;
        bool stop = false;
        bool dirty = false;
        if (!open) {
            RecordInfo info;
            info.error = recorder.error();
            info.tripMs = recorder.tripMs();
            if (!sink.begin(info)) {
                recorder.finish();
                return;
            }
            open = true;
            bytes = 0;
            stored = 0;
            lost_ = false;
            char header[MAX_HEADER];
            const size_t length = formatHeader(info, header, sizeof(header));
            stop = !put(sink, header, length);
            dirty = !stop;
        }
        Report batch[BATCH];
        size_t n;
        while (!stop && (n = recorder.take(batch, BATCH)) > 0) {
            for (size_t i = 0; i < n && !stop; i++) {
                char line[MAX_LINE];
                const size_t length = formatLine(batch[i], line, sizeof(line));
                stop = !put(sink, line, length);
                dirty = dirty || !stop;
            }
        }
        if (dirty) {
            stored = sink.sync();
            if (stored != bytes)
                stop = lost_ = true;
        }
        if (stop || recorder.drained()) {
            sink.end();
            recorder.finish();
            open = false;
        }
    }

    bool isOpen() const { return open; }
    // About the record that is open or was last closed; valid inside Sink::end().
    size_t bytesWritten() const { return bytes; }
    size_t bytesStored() const { return stored; } // as of its last sync
    bool lostData() const { return lost_; }       // the sink refused a write, or a sync stored less than was written

  private:
    static constexpr size_t BATCH = 16;

    // False when the record is full or the sink refused: either way the record ends here.
    bool put(Sink &sink, const char *data, size_t length) {
        if (bytes + length > MAX_RECORD_BYTES)
            return false;
        if (!sink.write(data, length)) {
            lost_ = true;
            return false;
        }
        bytes += length;
        return true;
    }

    bool open = false;
    size_t bytes = 0;
    size_t stored = 0;
    bool lost_ = false;
};

// Record numbers. A record's file is "<id>.csv"; ids start at 1 and only grow.
inline bool parseId(const std::string &text, uint32_t *id) {
    if (text.empty() || text.size() > 9 || text[0] == '0')
        return false;
    uint32_t value = 0;
    for (const char c : text) {
        if (c < '0' || c > '9')
            return false;
        value = value * 10 + static_cast<uint32_t>(c - '0');
    }
    *id = value;
    return true;
}

inline bool parseFileName(const std::string &name, uint32_t *id) {
    const std::string suffix = ".csv";
    if (name.size() <= suffix.size() || name.compare(name.size() - suffix.size(), suffix.size(), suffix) != 0)
        return false;
    return parseId(name.substr(0, name.size() - suffix.size()), id);
}

inline std::string fileName(uint32_t id) { return std::to_string(id) + ".csv"; }

inline uint32_t nextId(const std::vector<uint32_t> &ids) {
    return ids.empty() ? 1 : *std::max_element(ids.begin(), ids.end()) + 1;
}

// The records to delete so that at most KEEP_RECORDS remain: the lowest numbers.
inline std::vector<uint32_t> surplus(std::vector<uint32_t> ids) {
    std::sort(ids.begin(), ids.end());
    if (ids.size() <= KEEP_RECORDS)
        return {};
    ids.resize(ids.size() - KEEP_RECORDS);
    return ids;
}

// Whether a file with a record's name holds a record, from its first `length` bytes: it starts with the format line of
// any version, so records stay across an update and across a rollback to this firmware. A record's first sync commits
// the header and the whole ring together, so a file cut off before that sync is empty, and one that starts with a
// format line holds the reports from before its trip.
inline bool holdsRecord(const char *head, size_t length) {
    const size_t prefix = sizeof(FORMAT_PREFIX) - 1;
    if (length < prefix + 2 || memcmp(head, FORMAT_PREFIX, prefix) != 0)
        return false;
    size_t digits = 0;
    while (prefix + digits < length && head[prefix + digits] >= '0' && head[prefix + digits] <= '9')
        digits++;
    return digits > 0 && prefix + digits < length && head[prefix + digits] == '\n';
}

// A file in the record directory that has a record's name.
struct StoredFile {
    uint32_t id;
    bool holdsRecord;
};

// What to do with the directory before the next record: which files to delete and what number the record gets.
// Files that hold no record go first and count for nothing, so an empty file can never push out a record.
struct Housekeeping {
    std::vector<uint32_t> remove;
    uint32_t nextId = 1;
};

inline Housekeeping housekeeping(const std::vector<StoredFile> &files) {
    Housekeeping plan;
    std::vector<uint32_t> records;
    for (const auto &file : files)
        (file.holdsRecord ? records : plan.remove).push_back(file.id);
    plan.nextId = nextId(records);
    const auto old = surplus(records);
    plan.remove.insert(plan.remove.end(), old.begin(), old.end());
    return plan;
}

} // namespace flight_recorder

#endif // FLIGHTRECORDER_H

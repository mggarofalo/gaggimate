#ifndef NETWORKHEALTH_H
#define NETWORKHEALTH_H

#include <atomic>
#include <cstdint>

// What the display has seen of its own network since it started, kept so it can be read over the network afterwards.
// Until now only the serial log said why the display had gone quiet, and nobody reads that on a machine in use.
// Spec: openspec/specs/network-outage-record. No Arduino types, so it is unit-tested on the host
// (test/test_network_health).
//
// Three things can be told apart with it. The station lost the access point: `drops` rises, with the reason. The
// display could not send although the station was up: `probeFailures` rises, with the error. NetworkWatchdogPlugin
// gave up waiting and asked the station to reconnect, which ends every connection: `forcedReconnects` rises.
namespace network_health {

// A copy of the record, to report.
struct Snapshot {
    uint32_t drops;             // times the station lost the access point
    uint8_t dropReason;         // the reason of the last one (wifi_err_reason_t), 0 when there was none
    uint32_t probeFailures;     // watchdog probes that could not be sent
    int32_t probeError;         // errno after the last one that could not, 0 when there was none
    uint32_t forcedReconnects;  // times the watchdog asked the station to reconnect
    uint32_t outages;           // runs of failed probes; a run ends at a probe that is sent
    uint32_t outageAtS;         // uptime at the first failed probe of the last run, in seconds
    uint32_t outageForS;        // from then to its last failed probe, in seconds
    uint32_t outageHeapFree;    // internal heap free at the last run's first failed probe, in bytes
    uint32_t outageHeapLargest; // and its largest free block
};

// Writes a snapshot under the names the spec gives, into anything indexed by name (an ArduinoJson object on the
// display). Times are in seconds and sizes in bytes.
template <typename Object> void write(const Snapshot &s, Object &&out) {
    out["drops"] = s.drops;
    out["dropReason"] = s.dropReason;
    out["probeFailures"] = s.probeFailures;
    out["probeError"] = s.probeError;
    out["forcedReconnects"] = s.forcedReconnects;
    out["outages"] = s.outages;
    out["outageAt"] = s.outageAtS;
    out["outageFor"] = s.outageForS;
    out["outageHeapFree"] = s.outageHeapFree;
    out["outageHeapLargest"] = s.outageHeapLargest;
}

// Written from the Wi-Fi event task and from the main loop, read from the main loop, so every field is atomic.
// A snapshot taken while a probe is being recorded may mix that probe's fields with the one before.
class Record {
  public:
    void stationDropped(uint8_t reason) {
        dropReason = reason;
        drops++;
    }

    // A watchdog probe was sent: the run of failed ones, if there was one, has ended.
    void probeSent() { failing = false; }

    // A watchdog probe could not be sent. `error` is errno; the heap figures are the internal heap's as it is now,
    // and are kept from the first failure of a run.
    void probeFailed(int32_t error, uint32_t uptimeS, uint32_t heapFree, uint32_t heapLargest) {
        probeFailures++;
        probeError = error;
        if (!failing) {
            failing = true;
            outages++;
            outageAtS = uptimeS;
            outageHeapFree = heapFree;
            outageHeapLargest = heapLargest;
        }
        outageForS = uptimeS - outageAtS;
    }

    void reconnectForced() { forcedReconnects++; }

    Snapshot snapshot() const {
        return {drops,   dropReason, probeFailures, probeError,     forcedReconnects,
                outages, outageAtS,  outageForS,    outageHeapFree, outageHeapLargest};
    }

  private:
    std::atomic<uint32_t> drops{0};
    std::atomic<uint8_t> dropReason{0};
    std::atomic<uint32_t> probeFailures{0};
    std::atomic<int32_t> probeError{0};
    std::atomic<uint32_t> forcedReconnects{0};
    std::atomic<uint32_t> outages{0};
    std::atomic<uint32_t> outageAtS{0};
    std::atomic<uint32_t> outageForS{0};
    std::atomic<uint32_t> outageHeapFree{0};
    std::atomic<uint32_t> outageHeapLargest{0};
    std::atomic<bool> failing{false};
};

// The display's one record.
inline Record &record() {
    static Record instance;
    return instance;
}

} // namespace network_health

#endif // NETWORKHEALTH_H

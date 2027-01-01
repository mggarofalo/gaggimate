#pragma once

// Reads the machine's own telemetry from test/test_uncommanded_heat/data/ (see its README) as the sensor reports the
// display was sent, so the detector is tested against what the boiler really did.

#include <unity.h>

#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "display/core/BoilerReport.h"

namespace replay {

struct Run {
    std::vector<boiler_report::Report> reports;
    uint32_t tripMs = 0; // a flight record's trip_ms; 0 for an episode of the 1 Hz history
};

inline std::vector<std::string> split(const std::string &line) {
    std::vector<std::string> cells;
    std::stringstream in(line);
    std::string cell;
    while (std::getline(in, cell, ','))
        cells.push_back(cell);
    return cells;
}

inline std::ifstream open(const std::string &name) {
    const std::string here = __FILE__;
    const std::string candidates[] = {here.substr(0, here.find_last_of('/')) + "/data/" + name,
                                      "test/test_uncommanded_heat/data/" + name};
    for (const auto &path : candidates) {
        std::ifstream file(path);
        if (file)
            return file;
    }
    TEST_FAIL_MESSAGE(("could not read test/test_uncommanded_heat/data/" + name).c_str());
    return std::ifstream();
}

// A flight record (format v1): four reports a second, with the display's uptime.
// t_ms,mode,temp,target,pressure,heater_power,raw_temp,setpoint,heater_on,faults,trip_reason,peak
inline Run flightRecord(const std::string &name) {
    Run run;
    std::ifstream file = open(name);
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == 't')
            continue;
        if (line[0] == '#') {
            const size_t at = line.find("trip_ms=");
            if (at != std::string::npos)
                run.tripMs = static_cast<uint32_t>(std::strtoul(line.c_str() + at + 8, nullptr, 10));
            continue;
        }
        const std::vector<std::string> c = split(line);
        if (c.size() < 12)
            continue;
        boiler_report::Report r;
        r.ms = static_cast<uint32_t>(std::strtoul(c[0].c_str(), nullptr, 10));
        r.mode = static_cast<uint8_t>(std::atoi(c[1].c_str()));
        r.temperature = std::strtof(c[2].c_str(), nullptr);
        r.target = std::strtof(c[3].c_str(), nullptr);
        r.hasDiagnostics = !c[6].empty();
        r.diagnostics.rawTemperature = std::strtof(c[6].c_str(), nullptr);
        r.diagnostics.setpoint = std::strtof(c[7].c_str(), nullptr);
        r.diagnostics.heaterOnFraction = std::strtof(c[8].c_str(), nullptr);
        r.diagnostics.faults = static_cast<uint8_t>(std::atoi(c[9].c_str()));
        r.diagnostics.tripReason = static_cast<uint8_t>(std::atoi(c[10].c_str()));
        run.reports.push_back(r);
    }
    TEST_ASSERT_TRUE_MESSAGE(run.reports.size() > 100, name.c_str());
    return run;
}

// An episode of the 1 Hz history: one report a second, starting at `startMs` of uptime.
// t_s,mode,temp,raw_temp,heater_on,faults,trip_reason
inline Run history(const std::string &name, uint32_t startMs = 600000) {
    Run run;
    std::ifstream file = open(name);
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#' || line[0] == 't')
            continue;
        const std::vector<std::string> c = split(line);
        if (c.size() < 7)
            continue;
        boiler_report::Report r;
        r.ms = startMs + static_cast<uint32_t>(std::strtoul(c[0].c_str(), nullptr, 10)) * 1000;
        r.mode = static_cast<uint8_t>(std::atoi(c[1].c_str()));
        r.temperature = std::strtof(c[2].c_str(), nullptr);
        r.hasDiagnostics = true;
        r.diagnostics.rawTemperature = std::strtof(c[3].c_str(), nullptr);
        r.diagnostics.heaterOnFraction = std::strtof(c[4].c_str(), nullptr);
        r.diagnostics.faults = static_cast<uint8_t>(std::atoi(c[5].c_str()));
        r.diagnostics.tripReason = static_cast<uint8_t>(std::atoi(c[6].c_str()));
        run.reports.push_back(r);
    }
    TEST_ASSERT_TRUE_MESSAGE(run.reports.size() > 100, name.c_str());
    return run;
}

} // namespace replay

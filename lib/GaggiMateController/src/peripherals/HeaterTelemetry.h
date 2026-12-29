#ifndef HEATERTELEMETRY_H
#define HEATERTELEMETRY_H

// What a heater is really doing, as opposed to what its controller last computed. No Arduino types:
// test/test_heater_telemetry covers it.

// The heater power to publish: the control output while the heater regulates (PID or autotune), and 0 while it
// holds its pin off, whatever the control output was left at.
inline float reportedHeaterPower(bool regulating, float controlOutputPercent) { return regulating ? controlOutputPercent : 0.0f; }

#endif // HEATERTELEMETRY_H

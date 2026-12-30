## 1. Non-finite samples

- [x] 1.1 `ThermocoupleReadings::accept` treats a sample that is not finite as a failed read; `test/test_thermocouple_readings/` covers NaN, positive and negative infinity, ten of them in the window, and a good sample after a NaN
- [x] 1.2 Positive infinity still trips the latch, through `OverTemperatureLatch::trip`, without becoming the filtered temperature or the peak; both suites cover it

## 2. Checks and bookkeeping

- [x] 2.1 `pio test -e native`, `pio run -e controller`; `openspec validate nonfinite-sample --strict`

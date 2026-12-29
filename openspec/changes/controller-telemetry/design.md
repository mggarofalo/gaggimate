## Context

Single-boiler controller, as in the owner's machine. Three tasks touch the heater's state:

- The thermocouple task (`Max31855Thermocouple::loop`, every 250 ms) reads the MAX31855, counts failed reads over a window of 20, filters good samples (0.2 new, 0.8 old) and feeds the filtered value to `OverTemperatureLatch`. Once the latch has tripped, or half the window has failed, it calls the error callback on every cycle and returns before reading.
- The heater task (`Heater::loop`, every 10 ms) either autotunes, or holds the pin off (no setpoint, or sensor in error), or runs the PID and a software pulse-width modulation with a 1000 ms window. Every write to the pin goes through `Heater::writeOutput`.
- The main loop (`GaggiMateController::loop`, every 250 ms) sends `SensorData` unacknowledged; frames can be lost or coalesced.

What keeps the heater off after a trip is not the sensor. `thermalRunawayShutdown()` zeroes the heater's setpoint and sets `errorState` to `ERROR_CODE_RUNAWAY`; nothing ever sets `errorState` back (a ping clears only a timeout, and a ping timeout leaves a thermal fault alone), and the boiler, pump, valve and autotune handlers return early while it is set. `isErrorState()` of the thermocouple does not include the latch, today or after this change. So reading on after a trip cannot re-enable the heater: no setpoint can arrive.

Wire limits: a frame is at most 244 bytes (`BLE_MAX_DATAGRAM`; the endpoint's buffers are 256, the UART's protocol datagram 256). The handler table has 32 slots and payload tags run to 31, so a new payload type does not fit.

## Decisions

**Extract the reading rules before changing them.** The window, the filter and the latch move from `Max31855Thermocouple.cpp` into `ThermocoupleReadings.h`, a class with no Arduino types, with the behaviour unchanged and a native suite. The behaviour change is then a few lines in that class and its test. The three `MAX31855_*` window constants move with it, so there is one definition.

**After a trip, read on; after a sensor failure, stop as before.** `ThermocoupleReadings` answers two questions separately: `sensorFailed()` (half the window failed: stop reading, as upstream) and `overTemperature()` (report it, keep reading). The loop calls the error callback on every cycle in both cases, exactly as before, so the controller is re-told about the trip four times a second. Failed reads after a trip still count, so a thermocouple that dies after tripping stops being read as it would have.

**One nested message, one tag.** `SensorData.diagnostics = 18` of type `BoilerDiagnostics`, instead of six loose fields. One presence flag tells the display that the controller sends diagnostics at all; an old decoder skips one length-delimited field; the six values arrive together or not at all. It is a field of the existing `SensorData`, not a new payload type, so the handler table is untouched. Tags 6 and 10 to 16 are reserved by upstream and 17 is taken; 18 is the next free. It is not put in `BoilerReading`: that message is held four times in every `Payload`, and the display tracks one boiler.

**Fields and units.** Temperatures in °C as floats, like `BoilerReading.temperature`, and raw: no display offset is applied on the controller (the display subtracts its offset from readings and adds it to targets, so `setpoint` here is the display's target plus the offset). `faults` is a `uint32` bit mask so a bit can be added without a new tag. `trip_reason` is a proto enum. Zero means "none" for every field, which proto3 does not put on the wire, so a healthy report costs 13 to 18 bytes and a tripped one 27 (measured by `test_sensor_data_compat`: a one-boiler sensor frame goes from 64 to 91 bytes).

**The peak lives in the latch.** `OverTemperatureLatch` already sees every filtered temperature and knows when it tripped; it gains `peakSinceTrip()`. The peak is of the filtered temperature, the same quantity the trip compares and the display shows. The filter's time constant is about a second, far below the boiler's.

**The on-fraction is measured where the pin is written.** `Heater::writeOutput` is the only place the heater pin is written, so a `HeaterOutputMeter` there integrates the time the pin is held on (cumulative milliseconds, under a `std::mutex`, because `stop()` writes the pin from other tasks). It measures what the firmware did to the pin, after the pulse-width modulation, the dual-boiler coordinator and every safety stop; it does not measure the relay or the element. Reading the pin back with `digitalRead` was rejected: whether an output pin reads back depends on how the core configured it, and sampling adds nothing to integrating the writes.

**The fraction covers four reports, not one.** The pulse-width window is 1000 ms and a report goes out every 250 ms. A fraction over one report would read 1, 0.2, 0, 0 at 30 % duty, and a consumer that samples once a second (the bridge) would see whichever of those it lands on. Over the last four reports (`TrailingOnFraction`, about one second) every single value is the duty over one modulation window and is comparable with the published power; a lost frame loses nothing, because the next report covers the same time. The cost is that a change takes up to a second to show in full. Sending the cumulative on-time as a counter instead was considered (exact over any interval, the least code); it was not chosen because the brief asks for a fraction and the consumer would need the controller's clock to turn it into one.

**Heater power: report, don't touch the PID.** `Heater::output` is the PID's output variable and is left alone, so regulation resumes exactly as before. The heater records whether its last cycle regulated (PID or autotune) or held the pin off, and `getDutyCycle()` returns 0 in the second case through `reportedHeaterPower()`.

**Trip reason from who called.** `thermalRunawayShutdown()` takes the reason from its caller: the thermocouple's callback asks the sensor's diagnostics whether the latch tripped (else it failed), the thermistors' callbacks say sensor fault, the heaters' callbacks say autotune abort. A `TripRecord` keeps the first reason given and ignores later ones, so a sensor that fails after an over-temperature trip does not relabel it. Sensor diagnostics reach the controller through a new virtual `TemperatureSensor::diagnostics()` with an empty default, which the thermistors keep.

**The serial status summary prints the values.** No display shows the diagnostics yet, so the bench check reads them from the summary the controller already prints when `S` arrives on its USB serial port. It prints the meter's total on-time instead of the fraction: the fraction's window belongs to the sensor report, and a total that does not move is the plainest evidence that the pin stayed off.

**The display ignores the field.** Its sensor callback takes nine floats; widening it belongs with the recorder that will use the values. Decoding needs no code: the generated struct gains the field.

**Compatibility is proved with the real library.** `test_sensor_data_compat` links nanopb and two generated codecs: the fork's, and one generated from a copy of stock `v1.10.0`'s `gaggimate.proto`. The copy differs from stock only in its `package` line (`gaggimate_stock`), which changes the C names so both fit in one program and does not change the wire format. The native environment therefore gains nanopb and the generator, as the simulator environment has.

## Cost

- Heater task: one mutex lock, one `millis()` and a few integer operations per pin write, 100 writes a second. Estimated at under 10 µs per 10 ms cycle (under 0.1 %); not measured on hardware.
- Thermocouple task: one comparison more per cycle. After a trip it now reads the MAX31855 (a software SPI read of 32 bits) four times a second, as it does before a trip.
- Main loop: one ring of four samples and one message field per report.

## Upstream files edited

- `lib/NanoPbComm/proto/gaggimate.proto`: the protocol is defined there.
- `Max31855Thermocouple.{h,cpp}`: the loop and its state; they now delegate to the new header.
- `TemperatureSensor.h`: the controller holds sensors through this interface; one virtual with a default.
- `Heater.{h,cpp}`: the pin write and the three branches of `loop()` are there.
- `GaggiMateController.{h,cpp}`: the shutdown function, its callers and `sendSensorData`.
- `platformio.ini`: the native environment and its list of suites.

## Risks

- **A change that turns the heater on.** Mitigated by not touching the paths that set a setpoint or clear `errorState`; argued above and stated as a requirement. The bench check (heater pin low through a real trip) is the confirmation on hardware.
- **Readings after a trip that fail.** A thermocouple near its limits may start failing reads; the loop then stops as upstream and the temperature reads 0 once in error state. The fault bits say which happened.
- **Unsynchronised reads.** The main loop reads the thermocouple's values while its task writes them, as it already does for the temperature. A report can mix values from two adjacent cycles; each value is still a real one.
- **Rebase.** Edits in `Heater.cpp`, `Max31855Thermocouple.cpp` and `GaggiMateController.cpp` can conflict with upstream. If upstream takes field 18 of `SensorData` for something else, the fork must move its field and flash both boards together.

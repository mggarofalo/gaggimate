# boiler-telemetry Specification

## Purpose

Defines what the controller measures and reports about the boiler's temperature sensor and heater, so that an overshoot can be diagnosed from data. Upstream stops reading the thermocouple once it trips on over temperature, publishes the PID's last output as heater power even when the heater is off, and says nothing of the setpoint it holds, the pin it drives or why it tripped. The fork keeps measuring after a trip, publishes power 0 when not regulating, and adds an optional `diagnostics` field to `SensorData` without changing `PROTOCOL_VERSION`. Nothing here changes what the controller does to its outputs when it trips, and the one change to when it trips is that thermocouple samples which are not finite numbers count as failed reads. The rules are in `ThermocoupleReadings.h`, `OverTemperatureLatch.h`, `BoilerDiagnostics.h` and `HeaterTelemetry.h` under `lib/GaggiMateController/src/peripherals/`.

## Requirements

### Requirement: The thermocouple keeps measuring after an over-temperature trip
After the over-temperature latch has tripped, the controller SHALL keep reading and filtering the thermocouple, and the temperature it publishes SHALL follow those readings. The rules are in `lib/GaggiMateController/src/peripherals/ThermocoupleReadings.h`. A thermocouple that has failed too many reads still stops being read, as upstream.

#### Scenario: Boiler cools after a trip
- **WHEN** the filtered temperature has passed 170 °C and later samples read 120 °C
- **THEN** the published temperature falls towards 120 °C

#### Scenario: Boiler keeps heating after a trip
- **WHEN** the filtered temperature has passed 170 °C and later samples read 185 °C
- **THEN** the published temperature rises towards 185 °C

#### Scenario: Failed reads after a trip
- **WHEN** the latch has tripped and half of the last 20 reads have failed
- **THEN** the thermocouple is no longer read, as before the trip

### Requirement: A trip holds until power-off whatever is measured afterwards
A reading taken after the trip SHALL NOT clear the latch, turn the heater on, or let the controller accept boiler, pump, valve or autotune commands. The thermocouple SHALL report the trip to the controller on every reading cycle while it is tripped, as it did before readings continued. This change SHALL NOT make the heater turn on in any case where it stayed off before.

#### Scenario: Reading falls below the limit
- **WHEN** the latch has tripped and the filtered temperature falls to 90 °C
- **THEN** the latch is still tripped and the trip is still reported on every cycle

#### Scenario: Setpoint after a trip
- **WHEN** the controller has tripped and the display sends a boiler setpoint
- **THEN** the setpoint is ignored and the heater stays off

### Requirement: The sensor report carries boiler diagnostics
Each `SensorData` the controller sends SHALL carry the optional field `diagnostics` (tag 18, message `BoilerDiagnostics`) for the brew boiler and its heater, with the fields `raw_temperature`, `setpoint`, `heater_on_fraction`, `faults`, `trip_reason` and `peak_since_trip`. Temperatures are in °C without the display's offset, and 0 means none. `setpoint` SHALL be the temperature the controller holds for the heater.

#### Scenario: Normal heating
- **WHEN** the controller regulates to 101 °C and the latest sample reads 95.25 °C
- **THEN** the report's diagnostics have setpoint 101, raw temperature 95.25, no fault bits, trip reason 0 and peak 0

### Requirement: Sensor diagnostics describe the thermocouple
`raw_temperature` SHALL be the latest unfiltered sample, or 0 when the latest read failed. `faults` SHALL be a bit mask: value 1, at least one of the last 20 reads failed; value 2, the sensor is in its error state; value 4, the over-temperature latch has tripped. `peak_since_trip` SHALL be the highest filtered temperature from the trip onwards, or 0 before a trip. The dual boiler's thermistors report all three as 0.

#### Scenario: A failed read
- **WHEN** the latest thermocouple read failed
- **THEN** raw temperature is 0 and fault value 1 is set

#### Scenario: After a trip
- **WHEN** the latch tripped at 170.1 °C and the temperature then rose to 176 °C and fell to 150 °C
- **THEN** fault value 4 is set, the peak is 176 °C and the setpoint is 0

### Requirement: The heater on-fraction is what the firmware commanded at the pin
`heater_on_fraction` SHALL be the time the firmware held the heater pin on divided by the time elapsed, over the last four sensor reports (about one second, one window of the heater's pulse-width modulation), or over fewer while fewer exist. It SHALL be derived from the writes to the pin, not from the control output. The meter is in `lib/GaggiMateController/src/peripherals/HeaterTelemetry.h`.

#### Scenario: Heater off
- **WHEN** the pin has been off for the last four reports
- **THEN** the on-fraction is 0

#### Scenario: Partial duty
- **WHEN** the pin was on for 300 ms of each of the last several seconds
- **THEN** the on-fraction is 0.3

#### Scenario: Pin on while the control output is zero
- **WHEN** the pin has been held on for the last four reports and the published heater power is 0
- **THEN** the on-fraction is 1

### Requirement: Published heater power is zero when the heater is not regulating
The heater power in the sensor report SHALL be 0 whenever the heater is neither regulating to a setpoint nor autotuning: with no setpoint, with the sensor in its error state, and after a trip. While regulating or autotuning it SHALL be the control output, 0 to 100 %, as upstream.

#### Scenario: Standby after heating
- **WHEN** the heater regulated at 100 % and the setpoint is then set to 0
- **THEN** the published heater power is 0

#### Scenario: After a trip
- **WHEN** the heater regulated at 40 % when the controller tripped
- **THEN** the published heater power is 0

#### Scenario: Regulating
- **WHEN** the heater regulates and the control output is 40 %
- **THEN** the published heater power is 40

### Requirement: The first reason for a trip is reported
When the controller shuts down for a thermal fault it SHALL record why, and report it in `trip_reason` until power-off: 1 the thermocouple's over-temperature latch tripped; 2 a temperature sensor failed (too many failed thermocouple reads, or any failure of a dual-boiler thermistor); 3 the heater aborted an autotune (sensor fault or over temperature during the test). Later faults SHALL NOT replace the first reason. The error code sent to the display is unchanged (4).

#### Scenario: Over temperature
- **WHEN** the thermocouple's filtered temperature passes 170 °C and the controller shuts down
- **THEN** the trip reason is 1 and error 4 is sent

#### Scenario: Sensor fails after an over-temperature trip
- **WHEN** the controller has tripped for over temperature and the thermocouple then fails
- **THEN** the trip reason is still 1

### Requirement: The serial status summary shows the diagnostics
The status summary the controller prints on its USB serial port when it receives `S` SHALL include the raw temperature, the published heater power, the total time the heater pin has been driven on, the fault bits, the trip reason and the peak since the trip, so they can be read on a bench before any display shows them.

#### Scenario: Summary after a trip
- **WHEN** the controller has tripped for over temperature and `S` is sent on the serial port
- **THEN** the summary shows trip reason 1, fault value 4 and the peak temperature

### Requirement: Diagnostics do not break a board on stock firmware
The diagnostics SHALL be added without changing `PROTOCOL_VERSION`. A decoder built from stock `v1.10.0`'s protocol definition SHALL decode a sensor report that carries diagnostics, with every field it knows unchanged. A decoder built from the fork's definition SHALL decode a stock sensor report and find the diagnostics absent. A frame that carries a sensor report with diagnostics SHALL fit the link's 244-byte datagram.

#### Scenario: Fork controller, stock display
- **WHEN** a frame holding a sensor report with diagnostics is decoded with stock `v1.10.0`'s generated code
- **THEN** decoding succeeds and temperature, pressure, power, flows and level fields have the values that were sent

#### Scenario: Stock controller, fork display
- **WHEN** a frame encoded with stock `v1.10.0`'s generated code is decoded with the fork's
- **THEN** decoding succeeds, the diagnostics are absent and the other fields have the values that were sent

#### Scenario: Largest sensor frame
- **WHEN** a frame holds a volumetric measurement and a sensor report with four boilers and every field set
- **THEN** its encoded size is at most 244 bytes

### Requirement: The display publishes the diagnostics on the web socket
When the newest sensor report carried diagnostics, the display SHALL add an object `bd` to the fast `evt:status` frame on `/ws`. Its members are `rt` (latest unfiltered sample), `sp` (setpoint held), `on` (heater on-fraction, 0 to 1), `f` (fault bits), `tr` (trip reason) and `pk` (highest temperature since the trip), each with the meaning and zero value the controller gives it.

#### Scenario: Fork controller
- **WHEN** the controller reports raw sample 101.2 °C, setpoint 101 °C, on-fraction 0.25, faults 0, trip reason 0 and peak 0
- **THEN** the next fast frame has `bd` equal to `{"rt":101.2,"sp":101,"on":0.25,"f":0,"tr":0,"pk":0}`

### Requirement: Published diagnostics are the controller's own values
The temperatures in `bd` (`rt`, `sp`, `pk`) SHALL be in °C as the controller measured or holds them: the display's temperature offset is not subtracted. `ct` and `tt` in the same frame stay the displayed values.

#### Scenario: Offset of 8
- **WHEN** the display's offset is 8, the steam target is 130 °C and the controller reports a raw sample of 120 °C
- **THEN** `bd.sp` is 138, `bd.rt` is 120, and `tt` is 130

### Requirement: No diagnostics object without fresh diagnostics
The fast frame SHALL NOT contain `bd` when the newest sensor report carried no diagnostics, or when the newest diagnostics are more than two seconds old.

#### Scenario: Stock controller
- **WHEN** the controller's sensor reports carry no diagnostics
- **THEN** no frame contains `bd`

#### Scenario: Diagnostics stop
- **WHEN** diagnostics were being reported and no sensor report has arrived for more than two seconds
- **THEN** the next fast frame has no `bd`

### Requirement: A thermocouple sample that is not a finite number is a failed read
A thermocouple sample that is NaN, positive infinity or negative infinity SHALL be treated as a sample of zero or below: it counts as a failed read in the 20-read error window, `raw_temperature` is 0, and the filtered temperature does not change. The rule is in `lib/GaggiMateController/src/peripherals/ThermocoupleReadings.h`.

#### Scenario: NaN after good readings
- **WHEN** the filtered temperature is 93 °C and the next sample is NaN
- **THEN** the filtered temperature is still 93 °C, one failed read is counted, raw temperature is 0 and fault value 1 is set

#### Scenario: Good reading after NaN
- **WHEN** the filtered temperature is 93 °C, a sample is NaN and the next sample is 98 °C
- **THEN** the filtered temperature is 94 °C

#### Scenario: Ten in the window
- **WHEN** ten of the last 20 samples were not finite numbers
- **THEN** the sensor is in its error state, the published temperature is 0 and the thermocouple is no longer read

### Requirement: Only positive infinity among such samples trips the latch
NaN and negative infinity SHALL NOT trip the over-temperature latch. Positive infinity SHALL trip it on the sample that carries it, as it did before such samples were failed reads, and SHALL NOT be recorded as the peak: `peak_since_trip` stays 0 until a finite temperature is filtered after the trip.

#### Scenario: NaN near the limit
- **WHEN** the filtered temperature is 169 °C and the next samples are NaN and negative infinity
- **THEN** the latch is not tripped

#### Scenario: Positive infinity
- **WHEN** the filtered temperature is 93 °C and the next sample is positive infinity
- **THEN** the latch is tripped, one failed read is counted, the filtered temperature is still 93 °C and the peak is 0

#### Scenario: Readings after an infinite sample
- **WHEN** positive infinity has tripped the latch and later samples read 120 °C
- **THEN** the published temperature and the peak go towards 120 °C

### Requirement: The shutdown runs in the cycle of the sample that causes it
When a thermocouple sample trips the over-temperature latch, the thermocouple SHALL report the trip to the controller in the same reading cycle, after that sample has been filtered and before the cycle ends. When a read is the one that fails the sensor (half of the last 20 reads failed), the failure SHALL be reported in that cycle too. One cycle of the loop is `runThermocoupleCycle` in `lib/GaggiMateController/src/peripherals/ThermocoupleReadings.h`.

#### Scenario: The sample that trips
- **WHEN** the filtered temperature is 169.8 °C and the next sample takes it past 170 °C
- **THEN** the trip is reported to the controller in that cycle, once

#### Scenario: Cycles after the trip
- **WHEN** the latch has tripped
- **THEN** each later cycle reads a sample and then reports the trip, once per cycle

#### Scenario: The read that fails the sensor
- **WHEN** nine of the last 20 reads have failed and the next read fails
- **THEN** the failure is reported in that cycle, and later cycles report it without reading

#### Scenario: Healthy cycle
- **WHEN** a sample is read, the sensor has not failed and the latch has not tripped
- **THEN** nothing is reported

### Requirement: The temperature filter starts from the first good sample
The first good thermocouple sample after a restart SHALL become the filtered temperature as it is. Later good samples SHALL be filtered as before (a fifth of the new sample, four fifths of the old value). Until a good sample has been read the filtered temperature is 0 and the sensor is in its error state, as before.

#### Scenario: First sample
- **WHEN** the controller has just started and the first good sample reads 100 °C
- **THEN** the published temperature is 100 °C

#### Scenario: Second sample
- **WHEN** the first good sample read 100 °C and the next reads 110 °C
- **THEN** the published temperature is 102 °C

#### Scenario: Restart with a hot boiler
- **WHEN** the controller has just started and the first good sample reads 175 °C
- **THEN** the latch trips on that sample

#### Scenario: Failed reads before the first good one
- **WHEN** the first two reads after a restart fail and the third reads 95 °C
- **THEN** the published temperature is 0 for the first two and 95 °C after the third

### Requirement: The over-temperature fault bit and the trip reason agree in every report
A report with fault value 4 set SHALL have a `trip_reason` other than 0, and a report with `trip_reason` 1 SHALL have fault value 4 set. A report built after the latch has tripped and before the shutdown has recorded a reason SHALL carry `trip_reason` 1. The serial status summary follows the same rule. The rule is `reportedTripReason` in `lib/GaggiMateController/src/peripherals/BoilerDiagnostics.h`.

#### Scenario: Report built between the latch and the shutdown
- **WHEN** the latch has tripped and no reason has been recorded yet
- **THEN** the report has fault value 4 and trip reason 1

#### Scenario: Latch trips after an autotune abort
- **WHEN** the controller shut down for an autotune abort and the latch trips afterwards
- **THEN** the report has fault value 4 and trip reason 3

#### Scenario: No trip
- **WHEN** the latch has not tripped and no reason has been recorded
- **THEN** the report has trip reason 0 and fault value 4 is not set

### Requirement: A report that shows a trip is the controller's thermal error
When a sensor report's diagnostics carry a trip reason other than 0, or fault value 4, and the display does not hold error 4, the display SHALL act as it does when the controller reports error 4: it holds the error, goes to standby and tells its plugins, so the flight recorder runs. A lost Error frame therefore cannot hide a trip. The rule is `showsTrip` in `src/display/core/BoilerReport.h`.

#### Scenario: Error frame lost
- **WHEN** the display holds no error and a report arrives with trip reason 1
- **THEN** the display holds error 4 and is in standby

#### Scenario: Latch tripped, reason not yet set
- **WHEN** the display holds no error and a report arrives with faults 4 and trip reason 0
- **THEN** the display holds error 4

#### Scenario: Error already held
- **WHEN** the display holds error 4 and further reports show the trip
- **THEN** nothing changes and its plugins are not told again

#### Scenario: Failed reads only
- **WHEN** a report arrives with faults 1 and trip reason 0
- **THEN** the display holds no error

#### Scenario: Stock controller
- **WHEN** a report carries no diagnostics
- **THEN** the display's error is unchanged

### Requirement: Heater figures are named as commands
The on-fraction and the published heater power record what the firmware commanded. Neither board measures the element's current, so an element powered by another path (a switch wired around the relay, a relay failed closed) shows an on-fraction of 0. Wherever the fork shows or stores these figures it SHALL name them as commands: the dashboard tile is "Heater Command", translated in every catalogue. The names of status fields and of the bridge's metrics do not change.

#### Scenario: Element powered around the relay
- **WHEN** the pin has been off for the last four reports and the element is powered through the front-panel steam switch
- **THEN** the on-fraction is 0

#### Scenario: Dashboard tile
- **WHEN** the dashboard shows the heater tile
- **THEN** its label is "Heater Command"

### Requirement: The display publishes the switch inputs and the valve command
The display SHALL add an object `io` to every fast `evt:status` frame on `/ws`: `bs` and `ss`, the brew and steam switch inputs of the controller board as it last reported them (1 on, 0 off), and `v`, 1 when the display commands the brew valve open. The controller reports a switch when it changes, so `bs` and `ss` SHALL be null from the moment the link comes up until that switch has been reported. Nothing reports the valve's real state.

#### Scenario: Link just up
- **WHEN** the controller has connected and neither switch has changed since
- **THEN** `io` is `{"bs":null,"ss":null,"v":0}`

#### Scenario: Steam switch turned on
- **WHEN** the controller reports the steam switch pressed
- **THEN** `io.ss` is 1, and 0 after it reports it released

#### Scenario: Controller reconnects
- **WHEN** the link to the controller drops and comes back
- **THEN** `bs` and `ss` are null again until each switch is reported

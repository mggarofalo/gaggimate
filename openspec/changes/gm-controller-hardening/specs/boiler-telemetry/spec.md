## ADDED Requirements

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

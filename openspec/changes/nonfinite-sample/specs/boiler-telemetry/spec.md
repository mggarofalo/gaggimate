## ADDED Requirements

### Requirement: A thermocouple sample that is not a finite number is a failed read
A thermocouple sample that is NaN, positive infinity or negative infinity SHALL be treated exactly as a sample of zero or below: it counts as a failed read in the 20-read error window, `raw_temperature` is 0, and neither the filtered temperature nor the over-temperature latch changes. Positive infinity SHALL NOT trip the over-temperature latch. The rule is in `lib/GaggiMateController/src/peripherals/ThermocoupleReadings.h`.

#### Scenario: NaN after good readings
- **WHEN** the filtered temperature is 93 °C and the next sample is NaN
- **THEN** the filtered temperature is still 93 °C, one failed read is counted, raw temperature is 0 and fault value 1 is set

#### Scenario: Good reading after NaN
- **WHEN** a NaN sample is followed by a sample of 93 °C
- **THEN** the filtered temperature is a finite number that follows the 93 °C sample

#### Scenario: Positive infinity
- **WHEN** the filtered temperature is 93 °C and the next sample is positive infinity
- **THEN** the over-temperature latch is not tripped and one failed read is counted

#### Scenario: Ten in the window
- **WHEN** ten of the last 20 samples were not finite numbers
- **THEN** the sensor is in its error state, the published temperature is 0 and the thermocouple is no longer read

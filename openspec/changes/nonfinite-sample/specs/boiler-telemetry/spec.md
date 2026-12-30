## ADDED Requirements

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

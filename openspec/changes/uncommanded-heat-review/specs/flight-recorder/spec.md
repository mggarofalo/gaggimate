## MODIFIED Requirements

### Requirement: A record is a text file that describes itself
A record SHALL be a text file. Its first lines start with `#` and give the format version, which is 1, the record's number, the error code, the uptime at the trip, the UTC time when the display's clock is set (`unknown` otherwise), the temperature offset and the firmware version, and say that the heater and valve figures are commands, not measurements. One line of column names follows, then one line per report.

#### Scenario: Header
- **WHEN** record 3 is written for error 4 at uptime 123456 ms with offset 8 and no clock
- **THEN** it starts with `# gaggimate flight record v1` and a line holding `id=3 error=4 trip_ms=123456 utc=unknown offset=8`

## ADDED Requirements

### Requirement: New columns go at the end and keep the version
A column added to the record SHALL go after the last column of each line and be named in the line of column names, and the format version SHALL stay as it is. The version grows only for a change that a reader of the earlier layout would misread: a column removed, moved or given another meaning. Released firmware keeps only files whose first line is exactly `# gaggimate flight record v1`, so a record of this firmware survives a rollback to it.

#### Scenario: The five columns after `peak`
- **WHEN** a record is written with the columns `pump_power,valve_cmd,brew_sw,steam_sw,alarm` after `peak`
- **THEN** its first line is `# gaggimate flight record v1`

#### Scenario: Rolled back
- **WHEN** a display holding such a record is flashed with a release that accepts only `v1`
- **THEN** the record is kept, listed and served

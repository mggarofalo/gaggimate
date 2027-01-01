## MODIFIED Requirements

### Requirement: A thermal error writes the ring to storage at once
When the controller reports error 4, no record is being written and the ring holds a report from before the trip, the display SHALL create a record on its internal filesystem and write every report in the ring to it, without waiting for further reports and without doing anything slow first (pruning, measuring free space and choosing the record's number happen beforehand). No other error code of the controller starts a record.

#### Scenario: Trip
- **WHEN** 300 reports are in the ring and the controller reports error 4
- **THEN** a record exists holding those 300 reports and has been synced to storage

#### Scenario: Another error
- **WHEN** the controller reports an error other than 4
- **THEN** no record is written

#### Scenario: Error while a record is open
- **WHEN** a record is being written and error 4 is reported again
- **THEN** the open record continues and no second record is started

### Requirement: A record is a text file that describes itself
A record SHALL be a text file. Its first lines start with `#` and give the format version, which is 2, the record's number, the error code, the uptime at the trip, the UTC time when the display's clock is set (`unknown` otherwise), the temperature offset and the firmware version, and say that the heater and valve figures are commands, not measurements. One line of column names follows, then one line per report.

#### Scenario: Header
- **WHEN** record 3 is written for error 4 at uptime 123456 ms with offset 8 and no clock
- **THEN** it starts with `# gaggimate flight record v2` and a line holding `id=3 error=4 trip_ms=123456 utc=unknown offset=8`

### Requirement: One line per report, displayed and raw values side by side
The columns SHALL be `t_ms,mode,temp,target,pressure,heater_power,raw_temp,setpoint,heater_on,faults,trip_reason,peak,pump_power,valve_cmd,brew_sw,steam_sw,alarm`. `temp` and `target` are as displayed; `raw_temp`, `setpoint` and `peak` are the controller's own values with the offset still in them. The six columns from `raw_temp` to `peak` SHALL be empty for a report that carried no diagnostics.

#### Scenario: Report with diagnostics
- **WHEN** a report at uptime 123456 ms in steam mode has temperature 162.1, target 130, pressure 7.3, heater power 0, raw sample 170.1, setpoint 138, on-fraction 0, faults 4, trip reason 1 and peak 171.5, pump power 43, the valve commanded open, the brew switch off, the steam switch on and the alarm up
- **THEN** its line is `123456,2,162.1,130.0,7.30,0.0,170.1,138.0,0.00,4,1,171.5,43,1,0,1,1`

#### Scenario: Report from a stock controller
- **WHEN** a report carried no diagnostics, neither switch has been reported, the pump is off, the valve is not commanded and no alarm is up
- **THEN** its line ends with `,,,,,,,0,0,,,0`

### Requirement: A file that holds no record is not a record
A file in the record directory SHALL count as a record only when it starts with a format line: `# gaggimate flight record v`, a version number and a line end. When the display starts and when a record is closed, it SHALL delete every other file that has a record's name before it counts, numbers or prunes records. Such a file SHALL NOT be listed or served. A record cut off before its first sync, which leaves an empty file, therefore never causes a record to be deleted.

#### Scenario: Reset before the first sync
- **WHEN** records 1 to 4 exist, record 5 was created and the display was reset before anything in it reached storage
- **THEN** at the next start the empty file is deleted, records 1 to 4 remain and the next record is number 5

#### Scenario: Empty file is not listed
- **WHEN** the record directory holds record 1 and an empty file `2.csv`
- **THEN** `GET /api/flight-records` lists record 1 only and `GET /api/flight-records?id=2` is answered 404

#### Scenario: Five records
- **WHEN** records 1 to 5 each start with the format line and the display starts
- **THEN** record 1 is deleted and the next record is number 6

#### Scenario: Record written by an earlier firmware
- **WHEN** the record directory holds a record that starts with `# gaggimate flight record v1` and the display starts
- **THEN** the record is kept, listed and served

## ADDED Requirements

### Requirement: Each report carries the inputs, the pump, the valve command and the alarm
For each report in the ring the display SHALL also keep, and write as the last five columns: `pump_power`, the pump power in whole percent; `valve_cmd`, 1 when the display commands the brew valve open; `brew_sw` and `steam_sw`, 1 or 0 as the controller last reported that switch input of its board, and empty while it has not; and `alarm`, 1 while the uncommanded-heat alarm is up. The valve and heater figures are what was commanded; nothing reports their real state.

#### Scenario: Steam switch on
- **WHEN** the controller has reported the steam switch pressed and the brew switch not at all
- **THEN** `steam_sw` is 1 and `brew_sw` is empty

#### Scenario: Pump power out of range
- **WHEN** the pump power is not a number, below 0 or above 100
- **THEN** `pump_power` is 0, 0 or 100

### Requirement: The uncommanded-heat alarm starts a record
When the display raises its uncommanded-heat alarm (spec `uncommanded-heat`), no record is being written and the ring holds at least one report, the display SHALL create a record as for a thermal error, with `error=100` in its header. The alarm is the display's own finding, so no report from before it is asked for. An alarm restored at start writes no record.

#### Scenario: Alarm raised
- **WHEN** 300 reports are in the ring and the alarm is raised
- **THEN** a record with `error=100` holds those 300 reports, and the reports that follow have `alarm` 1

#### Scenario: Alarm during a trip's record
- **WHEN** a record is being written for error 4 and the alarm is raised
- **THEN** the open record continues, keeps `error=4` in its header, and its lines show `alarm` 1 from then on

#### Scenario: Trip during an alarm's record
- **WHEN** a record is being written for the alarm and the controller reports error 4
- **THEN** the open record continues and no second record is started

#### Scenario: Empty ring
- **WHEN** the ring is empty and the alarm is raised
- **THEN** no record is written

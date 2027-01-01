# flight-recorder Specification

## Purpose

Defines the record the display writes to its own storage around a thermal error, so that the seconds before and after an over-temperature trip survive the power being cut. On 2026-12-27 the machine was switched off 7 s after the first trip and nothing but a 10 s sample from the network remained. The display keeps the recent sensor reports in memory, writes them to its internal filesystem when the controller reports error 4, appends what follows within fixed bounds, and serves the records over the paired API. The rules are in `src/display/core/FlightRecorder.h`; `src/display/plugins/BoilerTelemetryPlugin.cpp` ties them to the controller link, a writer task, LittleFS and the web server. There is no screen or web page for the records.

## Requirements

### Requirement: The display keeps the recent sensor reports in memory
The display SHALL keep the last 480 sensor reports from the controller (120 s at four reports a second) in memory. For each it keeps the display's uptime in milliseconds, the mode, the published temperature and target (as displayed, the offset removed), the pressure, the heater power, and the controller's diagnostics when the report carried them. The rules are in `src/display/core/FlightRecorder.h`.

#### Scenario: More reports than the ring holds
- **WHEN** 500 reports have arrived
- **THEN** the ring holds the newest 480, oldest first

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

### Requirement: Reports after the trip are appended, within bounds
After the trip the display SHALL append each further report to the record, syncing at least once a second, until 720 reports (180 s) have been added after the trip. A record SHALL never exceed 96 KiB; a report that would pass that size ends the record.

#### Scenario: Power cut after the trip
- **WHEN** the display loses power 5 s after the trip
- **THEN** the record holds the ring and the reports of at least the first 4 s after the trip

#### Scenario: Error lasts
- **WHEN** the error is still present an hour after the trip
- **THEN** the record holds the ring and the 720 reports after it, and nothing more is written

### Requirement: At most four records are kept
The display SHALL keep at most four records and SHALL number each new record one above the highest number present. Older records are deleted, lowest number first, when a record is closed and when the display starts, never before a new record is written: while a fifth record is open, five exist.

#### Scenario: Fifth trip
- **WHEN** records 1 to 4 exist and a new record is written and closed
- **THEN** the new record is number 5 and record 1 has been deleted

#### Scenario: Power cut during the fifth record
- **WHEN** records 1 to 4 exist and the display loses power while record 5 is open
- **THEN** at the next start records 2 to 5 exist

### Requirement: Storage trouble never disturbs the machine
A record SHALL NOT be started when the filesystem has less than 160 KiB free. When creating or writing a record fails, the display SHALL close that record with what it holds and not retry until the next trip. Writing SHALL happen on a task of its own, so that neither the touch screen, the web server nor the link to the controller waits for the filesystem.

#### Scenario: Filesystem nearly full
- **WHEN** 100 KiB are free and the controller reports error 4
- **THEN** no record is written and the display carries on

#### Scenario: Write fails part-way
- **WHEN** a write fails while a record is open
- **THEN** the record is closed with what it has and no more is written to it

### Requirement: A record is a text file that describes itself
A record SHALL be a text file. Its first lines start with `#` and give the format version, which is 1, the record's number, the error code, the uptime at the trip, the UTC time when the display's clock is set (`unknown` otherwise), the temperature offset and the firmware version, and say that the heater and valve figures are commands, not measurements. One line of column names follows, then one line per report.

#### Scenario: Header
- **WHEN** record 3 is written for error 4 at uptime 123456 ms with offset 8 and no clock
- **THEN** it starts with `# gaggimate flight record v1` and a line holding `id=3 error=4 trip_ms=123456 utc=unknown offset=8`

### Requirement: One line per report, displayed and raw values side by side
The columns SHALL be `t_ms,mode,temp,target,pressure,heater_power,raw_temp,setpoint,heater_on,faults,trip_reason,peak,pump_power,valve_cmd,brew_sw,steam_sw,alarm`. `temp` and `target` are as displayed; `raw_temp`, `setpoint` and `peak` are the controller's own values with the offset still in them. The six columns from `raw_temp` to `peak` SHALL be empty for a report that carried no diagnostics.

#### Scenario: Report with diagnostics
- **WHEN** a report at uptime 123456 ms in steam mode has temperature 162.1, target 130, pressure 7.3, heater power 0, raw sample 170.1, setpoint 138, on-fraction 0, faults 4, trip reason 1 and peak 171.5, pump power 43, the valve commanded open, the brew switch off, the steam switch on and the alarm up
- **THEN** its line is `123456,2,162.1,130.0,7.30,0.0,170.1,138.0,0.00,4,1,171.5,43,1,0,1,1`

#### Scenario: Report from a stock controller
- **WHEN** a report carried no diagnostics, neither switch has been reported, the pump is off, the valve is not commanded and no alarm is up
- **THEN** its line ends with `,,,,,,,0,0,,,0`

### Requirement: Records are read over the paired API
`GET /api/flight-records` SHALL answer with one line per record, `id,bytes`, oldest first. `GET /api/flight-records?id=N` SHALL answer with record N, 404 when there is none, and 400 when `id` is not a number. Both paths are under `/api/`, so the rules of `client-pairing` apply to them unchanged. There is no route that deletes a record.

#### Scenario: Paired client
- **WHEN** pairing is required and a paired client signs `GET /api/flight-records?id=1`
- **THEN** the answer is the record's text

#### Scenario: Unpaired client
- **WHEN** pairing is required and the request carries no token
- **THEN** the answer is 401 and no part of a record

#### Scenario: No such record
- **WHEN** record 9 does not exist and `id=9` is requested
- **THEN** the answer is 404

### Requirement: A trip with no report from before it writes no record
A report is from before the trip when it carried no diagnostics, or when its diagnostics show no trip (trip reason 0 and fault value 4 clear). When error 4 is reported and no report in the ring is from before the trip, the display SHALL NOT write a record. Restarting the display while the controller stays tripped therefore cannot push out the record of the trip itself.

#### Scenario: Display restarts while the controller is tripped
- **WHEN** the display starts, every report it has received shows the trip, and the controller reports error 4
- **THEN** no record is written and the records already stored are untouched

#### Scenario: Error before any report
- **WHEN** the ring is empty and the controller reports error 4
- **THEN** no record is written

#### Scenario: Trip just after the link comes up
- **WHEN** the ring holds one report that shows no trip, then reports that show it, and the controller reports error 4
- **THEN** a record is written

#### Scenario: Stock controller
- **WHEN** the ring holds reports without diagnostics and the controller reports error 4
- **THEN** a record is written

### Requirement: A sync that did not reach storage ends the record
After each sync the display SHALL compare the size the filesystem holds for the record with the bytes it has written. When they differ, a write or the sync failed: the display SHALL close the record, write no more to it, and log both figures instead of reporting a complete record.

#### Scenario: Sync leaves less in storage than was written
- **WHEN** 27,000 bytes have been written to a record and after the sync the filesystem holds 4,096 of them
- **THEN** the record is closed, no more is written to it, and the log says 27,000 bytes were written and 4,096 reached storage

#### Scenario: Sync lands
- **WHEN** the filesystem holds every byte written after each sync
- **THEN** the record runs to its end and is logged as closed with its size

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

### Requirement: Each report carries the inputs, the pump, the valve command and the alarm
For each report in the ring the display SHALL also keep, and write as the last five columns: `pump_power` in whole percent; `valve_cmd`, 1 when the display commands the brew valve open; `brew_sw` and `steam_sw`, 1 or 0 as the controller last reported that switch, empty while it has not; and `alarm`: 1 while the uncommanded-heat alarm is up, 2 from an acknowledgement without a check until it is raised again or the display restarts, else 0.

#### Scenario: Steam switch on
- **WHEN** the controller has reported the steam switch pressed and the brew switch not at all
- **THEN** `steam_sw` is 1 and `brew_sw` is empty

#### Scenario: Pump power out of range
- **WHEN** the pump power is not a number, below 0 or above 100
- **THEN** `pump_power` is 0, 0 or 100

#### Scenario: Acknowledged without a check, then found again
- **WHEN** the alarm is acknowledged with no reading of the boiler, and 30 s later the alarm is raised again
- **THEN** the record that is started shows `alarm` 1, then 2 for 30 s, then 1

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

### Requirement: New columns go at the end and keep the version
A column added to the record SHALL go after the last column of each line and be named in the line of column names, and the format version SHALL stay as it is. The version grows only for a change that a reader of the earlier layout would misread: a column removed, moved or given another meaning. Released firmware keeps only files whose first line is exactly `# gaggimate flight record v1`, so a record of this firmware survives a rollback to it.

#### Scenario: The five columns after `peak`
- **WHEN** a record is written with the columns `pump_power,valve_cmd,brew_sw,steam_sw,alarm` after `peak`
- **THEN** its first line is `# gaggimate flight record v1`

#### Scenario: Rolled back
- **WHEN** a display holding such a record is flashed with a release that accepts only `v1`
- **THEN** the record is kept, listed and served

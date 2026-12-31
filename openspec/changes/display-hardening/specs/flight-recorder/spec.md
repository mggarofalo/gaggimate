## MODIFIED Requirements

### Requirement: A thermal error writes the ring to storage at once
When the controller reports error 4, no record is being written and the ring holds a report from before the trip, the display SHALL create a record on its internal filesystem and write every report in the ring to it, without waiting for further reports and without doing anything slow first (pruning, measuring free space and choosing the record's number happen beforehand). No other error code starts a record.

#### Scenario: Trip
- **WHEN** 300 reports are in the ring and the controller reports error 4
- **THEN** a record exists holding those 300 reports and has been synced to storage

#### Scenario: Another error
- **WHEN** the controller reports an error other than 4
- **THEN** no record is written

#### Scenario: Error while a record is open
- **WHEN** a record is being written and error 4 is reported again
- **THEN** the open record continues and no second record is started

## ADDED Requirements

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

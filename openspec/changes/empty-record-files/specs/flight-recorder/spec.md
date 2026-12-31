## ADDED Requirements

### Requirement: A file that holds no record is not a record
A file in the record directory SHALL count as a record only when it starts with the format line `# gaggimate flight record v1`. When the display starts and when a record is closed, it SHALL delete every other file that has a record's name before it counts, numbers or prunes records. Such a file SHALL NOT be listed or served. A record cut off before its first sync, which leaves an empty file, therefore never causes a record to be deleted.

#### Scenario: Reset before the first sync
- **WHEN** records 1 to 4 exist, record 5 was created and the display was reset before anything in it reached storage
- **THEN** at the next start the empty file is deleted, records 1 to 4 remain and the next record is number 5

#### Scenario: Empty file is not listed
- **WHEN** the record directory holds record 1 and an empty file `2.csv`
- **THEN** `GET /api/flight-records` lists record 1 only and `GET /api/flight-records?id=2` is answered 404

#### Scenario: Five records
- **WHEN** records 1 to 5 each start with the format line and the display starts
- **THEN** record 1 is deleted and the next record is number 6

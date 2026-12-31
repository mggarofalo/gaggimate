## 1. Files that hold no record

- [ ] 1.1 `holdsRecord` and `housekeeping` in `FlightRecorder.h`; the header is built from the same format line; `test/test_flight_recorder/` covers an empty file, a file of other text, the bench case (four records and an empty fifth) and five records
- [ ] 1.2 `BoilerTelemetryPlugin` deletes such files before it numbers and prunes, and neither lists nor serves them; `scripts/flight_recorder_simtest.py` plants an empty file

## 2. Timing

- [ ] 2.1 One log line at a record's first sync: bytes stored and milliseconds since the trip

## 3. Checks and bookkeeping

- [ ] 3.1 FORK.md
- [ ] 3.2 `pio test -e native`, `pio run -e display -e display-sim`; `openspec validate empty-record-files --strict`

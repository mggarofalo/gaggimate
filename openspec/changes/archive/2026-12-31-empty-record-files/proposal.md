## Why

On the bench (2026-12-31) the display was reset 0.61 s after a trip. The new record's file had been created and nothing in it had reached flash, so `/fr` held `1.csv` to `4.csv` and an empty `5.csv`. At the next start the display counted five records and deleted `1.csv`, the complete record of a real trip, to keep four files, one of them empty.

## What Changes

- **A file that holds no record is not a record.** A file in the record directory counts as a record only if it starts with the format line. Any other file with a record's name (an empty one above all) is deleted when the display starts and when a record is closed, before records are counted, numbered or pruned. It is never listed or served.
- **The write at the trip is timed.** One log line gives the time from the trip to the return of the record's first sync, and the bytes that sync stored.

Runs on the display only. `PROTOCOL_VERSION` does not change, nor does the record's format or the API's shape. Not a breaking change.

Decided against, for now: making the rows nearest the trip durable first (see design.md).

Out of scope: ranking records by how much history they hold. Since `display-hardening` a record is only started with a report from before the trip, and its first sync commits the header and the whole ring together, so a file that starts with the format line holds a trip's history. The two records without history that the bench display already holds are from the earlier build and are pruned in the normal order.

Upstream candidate: no.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `flight-recorder`: which files count as records.

## Impact

- Edited (fork files): `src/display/core/FlightRecorder.h`, `src/display/plugins/BoilerTelemetryPlugin.{h,cpp}`, `test/test_flight_recorder/`, `scripts/flight_recorder_simtest.py`.
- A new display build has to be flashed or installed through the update flow.

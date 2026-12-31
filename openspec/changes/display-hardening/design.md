## Context

The recorder's rules are in `src/display/core/FlightRecorder.h` and are tested on the host; `BoilerTelemetryPlugin` ties them to LittleFS and the controller link. The display's error is set in one place, the handler for the controller's Error frame in `Controller.cpp`.

## Decisions

### Detecting a failed sync: compare sizes

`Sink::sync()` returns the number of bytes storage holds for the record, and the writer compares it with what it wrote. On the device that number is `File::size()` after `File::flush()`.

Why this is sound, from the sources of the versions the build uses (Arduino core 2.0.17, esp_littlefs 41873c2):

- `VFSFileImpl::flush()` calls `fflush` then `fsync` and drops both results (`libraries/FS/src/vfs_api.cpp`). `fsync` reaches `lfs_file_sync`.
- `VFSFileImpl::size()` calls `stat()` on the path once the file has been written to. esp_littlefs answers `stat` with `lfs_stat`, which reads the file's directory entry. LittleFS updates that entry only when a sync or close commits, so the size is what a power cut would leave.
- A failed `fflush` (the write was refused) or a failed `lfs_file_sync` leaves the entry at its last committed size, which is less than the bytes written. If `stat` itself fails, `size()` returns the size it last read, which is also less.

Alternative considered: open the record with `fopen` and read the results of `fflush` and `fsync`. Also sound, but it hard-codes the mount point, needs a second code path for the simulator, and checks the calls rather than the outcome.

Cost: one directory lookup per sync, at most once a second while a record is open.

### A trip without history writes no record

`Recorder::trip()` starts a record only if the ring holds at least one report from before the trip: a report whose diagnostics show no trip, or a report without diagnostics.

- A display that restarts against a tripped controller receives only reports that show the trip, so it writes nothing, however often it restarts.
- A real trip a quarter of a second after the link comes up has one report before it and is recorded.
- The rule looks only at what is in memory. It needs no timer, no state kept across restarts and no reading of old records.

Alternatives considered:

- *Never prune a record with history for one without.* The pruner would have to know which records have history, from their names or by reading them, and records without history would still be written and still fill the list.
- *Ignore an error for some seconds after the link comes up.* Drops a real early trip, and the right number of seconds is a guess.
- *Keep the display's error across restarts.* State in flash that can go stale, and it does not cover a trip taken from the diagnostics.

What the rule does not cover:

- A controller that restarts again and again with a lasting fault trips afresh each time, with history, and each trip is a record. Enough of them prune the first. Those are real trips.
- A stock controller sends no diagnostics, so any report counts as history. If its reports arrive before its resent error, a record without history is still written.
- A trip while the display is off or restarting is not recorded. There are no rows from before it to keep, and the live diagnostics still give the reason and the peak.

### A trip from the diagnostics goes through the same handler

`BoilerTelemetryPlugin` receives every report on the comms dispatch task, which is also the task that handles the Error frame. When a report shows a trip it calls the controller's error handler with error 4. The handler already ignores an error it holds, so a report that repeats the trip four times a second does nothing.

"Shows a trip" is one predicate, `boiler_report::showsTrip`, used here and by the recorder's history rule: the trip reason is not zero, or the over-temperature fault bit is set. The controller sets the reason before it sends error 4 and clears neither until it restarts. The fault bit can lead the reason by one 250 ms cycle; the shutdown follows it without condition.

### Upstream files edited

- `src/display/core/Controller.h` and `.cpp`: the body of the `comms.onError` lambda moves to `Controller::onControllerError(int)`, because the plugin has to reach it and a lambda cannot be called from outside. One line registers `StackMonitorPlugin`.

## Risks

- If `File::size()` did not track the committed size on the device, every record would end at its first sync, holding the ring but no rows after the trip. The bench record of 2026-12-31 (62,238 bytes listed and fetched) was listed by the same `stat` call. Check once on the bench: the display logs `Flight record <n> closed after <bytes> bytes` and not `is incomplete`.

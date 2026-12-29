## Context

The display receives a sensor report from the controller four times a second on the comms task (`GaggiMateClient`'s pump task). `Controller` keeps the published values (temperature with the offset subtracted, pressure, heater power). The fork's controller adds `diagnostics` to the report; `GaggiMateClient` decodes it and nothing reads it. Thermal and unknown errors latch on the display until it restarts.

The web socket's fast frame is built every 500 ms on the loop task, and `WebSocketHandler::registerStatusProvider` lets a plugin add fields to it. Plugins get the web server through the `webui:server:register` event, and every path under `/api/` is checked by `ClientAuthPlugin`'s middleware before a handler runs.

The orchestrating agent's brief set the outline (recorder on the display, RAM ring written at the trip, cap at 130 °C displayed, from the design synthesis for the incident). The sizes, the format and the key names below are this change's own choices.

## Decisions

**One plugin, fed by one new client callback.** `GaggiMateClient` gains `onBoilerDiagnostics`, called once for every sensor report after the existing sensor callback, with a flag saying whether the report carried diagnostics. `BoilerTelemetryPlugin` takes that callback, reads the values `Controller` has just published, and builds one `boiler_report::Report`. It hands the report to the recorder and keeps the diagnostics for the web socket. Changing the existing sensor callback's nine-argument signature would touch upstream lines in the client, the simulator's mock and `Controller`; a second callback touches none of them.

**The recorder's rules are in a header with no Arduino types** (`FlightRecorder.h`): the ring, the state (idle or recording), what is still to be written, the line format, the size bounds, which old records to delete. It writes through a small `Sink` interface, so native tests drive it with a sink that fails on request. The plugin supplies the sink that uses LittleFS.

**Writing happens on its own low-priority task.** The trip is seen on the comms task; a write there would stall the controller link, and a write on the loop task would stall the web server and pings. The comms task only marks the trip and wakes the writer. The writer copies reports out of the ring in small batches under a mutex and writes outside it. The simulator has no tasks, so there the plugin's `loop()` does the writer's work.

**Nothing slow before the first sync.** The directory is made, old records are pruned, the next record number is chosen and free space is checked when the plugin starts and after each record, not at the trip. At the trip the writer opens one file, writes the header and the ring (about 27 KB), and syncs once. Then it appends once a second, syncing each time, so a power cut loses at most the last second.

**Sizes.** Ring: 480 reports (120 s; the two overshoots took 76 s and 83 s from steam selected to the trip). After the trip: 720 more reports (180 s; the reading peaked within 30 s of the heater going off and the controller reports the peak since the trip anyway). A record is at most 96 KiB whatever the line length. Four records are kept; the surplus is deleted after a record closes and at start-up, so an old record is never deleted before the new one is on storage. A record is not started when the filesystem has less than 160 KiB free.

**Format: text, one report a line.** Lines starting `#` describe the record (number, error code, uptime at the trip, UTC time when the clock is set, the temperature offset, firmware version). Then a CSV header and one row per report. Columns from diagnostics are empty when the report had none. Text costs about 55 bytes a row against about 40 for binary and needs no tool to read.

**Internal filesystem, always.** Shot history moves to the SD card when one is present; the records do not, because a card can be missing or removed and the internal filesystem cannot.

**Routes.** `GET /api/flight-records` lists the records, one `id,bytes` line each. `GET /api/flight-records?id=N` returns one. Both sit under `/api/`, so the pairing middleware and the Origin check cover them with no extra code. Both answer 503 during a firmware update, as the history routes do.

**Web socket keys.** An object `bd` in the fast frame: `rt` raw temperature, `sp` setpoint, `on` heater on-fraction, `f` fault bits, `tr` trip reason, `pk` peak since the trip. Temperatures are the controller's own, in °C, with the display's offset still in them; `ct` and `tt` in the same frame are the displayed values. `bd` is left out when the newest diagnostics are older than two seconds, which covers a controller that stops sending them and a lost link.

**The trigger is error 4 as the display sees it.** The display's `controller:error` event fires once per latched error, so one trip gives one record. A second record needs a display restart or a different error in between.

**Steam cap.** `temperature_limits::clampSteamTarget` is `clampTarget` with a lower top, `STEAM_TARGET_CAP`. The settings getter uses it, so every reader gets the capped value. The setter limits what it stores, and does nothing when the new value equals the steam target already in use: entering steam mode and saving the settings page both write back the value they read, and without that rule either would replace a stored 155 with 130.

## Cost

- RAM: 480 reports of 44 bytes, about 21 KB, allocated once (PSRAM on the display).
- Flash: a record is about 27 KB at the trip plus about 220 bytes a second, at most 96 KiB. A sync is `fflush` plus `fsync` (`VFSFileImpl::flush` in the Arduino core). As far as I know LittleFS then copies the file's last block to a fresh one at the next append, which would make a full record cost about 190 block erases, spread over the free blocks by wear levelling; LittleFS's source is not in the build tree, so that figure is not checked. Either way a record is written once per trip, and trips are rare.
- Web socket: about 60 bytes more per fast frame when diagnostics are present.

## Upstream files edited

- `lib/NanoPbComm/src/GaggiMateClient.h` and `.cpp`: the callback type, its setter, and one call at the end of the sensor handler. The decoded struct lives there; nothing else can reach it.
- `src/display/core/Controller.cpp`: one line registering the plugin, and the steam raise and lower handlers use `clampSteamTarget` (they already carry the fork's `clampTarget`).
- `src/display/core/Settings.h` and `.cpp`: the steam getter and setter, already edited by the fork.
- `sim/comms/GaggiMateClient.h` and `.cpp`, `sim/SimConsole.cpp`, `sim/README.md`: the mock client can send diagnostics and raise an error on a console command.

## Risks

- **Time to storage is not measured.** Seven 4 KiB blocks have to be erased and written; on this flash that should take well under a second, but only the bench shows it. The checklist has a pulled-plug test.
- **A write fails or the filesystem is full.** The record is closed with what it has; nothing retries until the next trip. The Arduino file API reports a short write but not a failed sync, so a filesystem that fills during a record can go unnoticed: the writer then keeps trying once a second until the record's bounds end it, at most 180 s. Only the writer task and the two HTTP handlers wait on the filesystem.
- **The ring fills faster than the writer drains it.** The oldest unwritten reports are dropped. That needs the writer to be stalled for 120 s.
- **A record is read while it is being written.** The reader gets what was last synced.
- **The cap weakens steam.** It is one constant; raising it needs a new display build.

## Why

On 2 January 2027 the display stopped answering its network three times, for about 18 seconds each: no reply to pings, no new connections, and its open connections never heard from again. Twice it happened while a browser was loading the web UI after an update, and a file of the Settings page was cut off partway (see `route-chunk-retry`); the third time it was reproduced by fetching the web UI's files two at a time. The proxy in front of the display waited its full 60 seconds each time, because the display did not close the connections: it had forgotten them.

What the display made of it is not known. Every outage lasted about as long as `NetworkWatchdogPlugin` waits before it tells the station to reconnect (15 seconds) plus a rejoin, which suggests the display could not send while the station still counted as connected. But the watchdog, the Wi-Fi events and the heap figures are written only to the serial log, and nobody reads that on a machine in a kitchen. So the cause (the access point dropping the station, the display out of buffers or memory, or something else) cannot be told from outside, and no fix can be shown to work.

## What Changes

- The display keeps a record of its network since it started: how often the station lost the access point and the last reason; how many watchdog probes could not be sent and the last error; how often the watchdog forced a reconnect; and for the last run of failed probes, when it began, how long it lasted, and the internal heap as it began.
- The `res:ota-settings` message, which already carries the heap figures, carries the record as `net`, and the internal heap's low-water mark as `heapMin`.

Not in this change:
- A fix for the outage. Nothing here changes when the watchdog acts or how the display sends.
- Showing the record in the web UI, or recording it in the bridge. The bridge reads `res:ota-settings` already and can log the new fields.
- Keeping the record across a restart.

Runs on the display only. `PROTOCOL_VERSION` does not change.

Upstream candidate: yes, the watchdog and the message are upstream's.

## Capabilities

### New Capabilities
- `network-outage-record`: what the display records of its own network outages and where it reports it.

### Modified Capabilities

None.

## Impact

- New: `src/display/core/NetworkHealth.h`, `test/test_network_health/`.
- Upstream files edited, each because the fact is only known there: `src/display/plugins/NetworkWatchdogPlugin.cpp` (the probe's result, the forced reconnect), `src/display/core/Controller.cpp` (the station's disconnect event), `src/display/plugins/WebUIPlugin.cpp` (the message).
- FORK.md.

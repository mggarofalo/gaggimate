## 1. The record

- [x] 1.1 `src/display/core/NetworkHealth.h`: the record and its snapshot; `test/test_network_health/`

## 2. What feeds it and where it is read

- [x] 2.1 `NetworkWatchdogPlugin` records each probe and each forced reconnect; `Controller` records each station disconnect
- [x] 2.2 `res:ota-settings` carries `net` and `heapMin`; checked against the simulator
- [x] 2.3 FORK.md: the new files, the edited upstream files, and how to read the record

## 3. Checks

- [x] 3.1 The checks in FORK.md under "CI"; `openspec validate network-outage-record --strict`

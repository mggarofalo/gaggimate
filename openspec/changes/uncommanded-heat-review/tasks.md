## 1. Refactoring (behaviour unchanged)

- [ ] 1.1 `uncommanded_heat::StoredAlarm` in `UncommandedHeat.h` holds what storage has and when to write; `Controller::storeUncommandedHeat` asks it. The comparison is the old one, written for 32 bits.

## 2. Fixes, each with its native test

- [ ] 2.1 Storage is written at any uptime: `StoredAlarm` keeps a flag for a failed write; tests across 24.9 days and the wrap
- [ ] 2.2 A second that cannot be judged pauses the acknowledgement's count; tests with a gap, a second of failed reads and regular stalls
- [ ] 2.3 Jumps of the sensor are taken off the rise; tests with two and three steps, and that a real ramp is found as before
- [ ] 2.4 An alarm that cannot be checked for 120 s can be acknowledged: `Status::unread`, `uh.u`, the panel's and the banner's words; native and web tests
- [ ] 2.5 The flight record's first line is `v1`; tests
- [ ] 2.6 `sys.t` and `sys.d` in every system state; the banner goes by them; web tests

## 3. Checks and bookkeeping

- [ ] 3.1 `FORK.md` (setpoint 0; the ways out of an alarm; the record's version), `docs/websocket-api.yaml`, both simulator scripts
- [ ] 3.2 Every native suite, the web lint and tests, the four builds, both simulator scripts, the reviewer's probe against the new header

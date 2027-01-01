## 1. Fixes, each with its native test

- [ ] 1.1 Jumps are measured from the highest level reached, with the sensor's wobble allowed for: `Detector::jumpsSince`. Tests: the reviewer's table of low samples on flight record 10, a ramp with low samples, steps with flicker
- [ ] 1.2 The count of seconds at rest starts again when the alarm is raised, and 90 s after the last judged second; `Detector::forgotHistory` goes
- [ ] 1.3 `Ack::ClearedUnchecked`; the log line; the `alarm` column's value 2; the panel's words between the taps

## 2. Checks and bookkeeping

- [ ] 2.1 `FORK.md` (notes D, E and F, the `alarm` column), the simulator script
- [ ] 2.2 Every native suite, the web tests, the four builds, both simulator scripts, both reviewers' probes against the new header

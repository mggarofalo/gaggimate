## Context

The second review is at `~/.local/state/handoffs/gm-rereview-29-31/report.md` on the machine the work was done on, with its probes beside it. Its lettering is used here.

## Decisions

**A. The level a jump is measured from.** `Detector::jumpsSince` walks from the lag to now with a level and the age at which the reading was last at it.

- Start: the highest of the lowest samples of the three seconds that end at the lag (or of the nearest older second with a reading). One low sample there is then not a level to jump up from; "now" is the lowest of three seconds for the mirror reason.
- For each later second with a reading: what its lowest sample stands above the level, beyond 2.0 °C for each second since the reading was last at the level, is a jump.
- When its lowest sample is no more than `LEVEL_NOISE` (1.0 °C) below the level, the reading is at the level: the level becomes the higher of the two and the age is this second's. Otherwise nothing moves.

So a fall earns nothing on the way back, however deep or long, and the seconds spent below the level are allowed 2 °C each like seconds without a reading, which is what they are worth: a heater could have been heating behind a sensor that read low.

- Why not the reviewer's two lines (level and age move only when the reading is at or above the level): the sensor's converter flickers by a step of 0.25 °C. After one high sample the level is a step above where the reading mostly sits, the age stops moving, and the allowance grows by 2 °C a second until the reading touches the level again. A step of the sensor that arrives in that time earns no credit. Run with 20 seeds over the first review's step cases: alarm in 379 of 1,920 runs with one step of flicker and 544 with two; 0 with the tolerance. On the reviewer's own table (flight record 10 with one sample in every 5, 10 or 20 s reading 2.8 to 7.8 °C low) both forms find the event 7.6 to 10.6 s after the trip, as the rule before the step fix did.
- `LEVEL_NOISE` is a new constant. 1.0 °C is four steps of the converter and well under the 2.8 °C of the smallest low sample in the records. A fall of less than that is not a new level either (the level only rises); it only keeps the allowance from growing.
- Against the records: the event is found at the same report. The nearest miss in normal use goes back to 2.75 °C (standby), where it was before the step fix: the 1.5 °C of the fix round was credit earned by that record's two low samples, which is the fault being fixed.

**B and C. When the count starts again.** `Monitor` sets the count to 0 when it raises the alarm, and when a judged second comes 90 s or more after the one before it. At a judged second the three newest seconds have readings; 90 s later the newest of those has left the reference (45 to 89 s back), so nothing from before is in it and a rise in between would go unseen. That is exact, and it covers the silence that empties the history, so `Detector::forgotHistory` goes.

**G. The kind of acknowledgement.** `Ack` gains `ClearedUnchecked`. The alarm's state becomes one of none, up, and cleared unchecked (until raised again or a restart), kept in one atomic, and that number is the flight record's `alarm` column. A record shows it when one is open at the acknowledgement or starts within the two minutes its ring holds, which is the case that matters: acknowledged blind, then found again.

## Upstream files edited

- `src/display/core/Controller.cpp`: the acknowledgement's log line says which kind (a fork line).

## Measured after the change

- The reviewer's table on flight record 10 (one sample 2.8 to 7.8 °C low every 5, 10 or 20 s): found 7.6 to 10.6 s after the trip in every case. A ramp of 1.2 °C/s with samples 3 to 30 °C low every 5 to 20 s: found in 15 s, as without them.
- Gaussian noise on every sample of a 1.2 °C/s ramp: found in 200 of 200 runs at a standard deviation of 4 °C, mean 40 s (was 77 of 200).
- Not changed: a sample that reads 5 °C or more low in every 3 s still hides record 10, because "now" is the lowest sample of 3 s. The rule before jumps were taken off did the same.
- A silence of 86 s that ends on a second's boundary now also starts the count again, where a reading from before was in fact still in the reference: the rule goes by what a judged second guarantees, not by what a given second happened to hold. The cost is a wait of two minutes more.

## Risks

- A sensor that reads low for most of the time (a failing junction) makes most seconds "without a reading" for the jump term, so sensor steps during it earn less credit and the alarm can be raised by them. The alarm then points at a sensor that needs attention; the cost is an acknowledgement.

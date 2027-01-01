## Context

The review is at `~/.local/state/handoffs/gm-review-29-31/report.md` on the machine the work was done on; its probe's sources and output are beside it. Its numbering is used here. The rule's frame and its constants (8 °C, 2 °C for a second of commanded heat, lags of 20 and 45 s, 120 s at rest) are unchanged.

## Decisions

**1. Storage: a flag, not a time that may never have been set.** `uncommanded_heat::StoredAlarm` holds what storage has, whether a write failed and when. `due(latched, nowMs)` is true when storage differs and no failed write is younger than 5 s, by unsigned subtraction, which is right across the clock's wrap. The refactoring step moves the old logic there unchanged, with the 32-bit signed difference written out (`long` is 64 bits on the host, so the fault could not be shown there before), and the test that fails on it is added with the fix.

**2. The count pauses.** `Monitor` counts a second toward the 120 only when the rule has its samples and the boiler is at rest, and sets the count to 0 only when it has its samples and the boiler is not. A second it cannot judge leaves the count alone. The reference is still everything from 45 to 90 s back, so a rise during a gap is seen when the reports return: the first judged second after it is not at rest. A silence of more than 90 s empties the history, so nothing would show such a rise; it sets the count to 0. Against the reviewer's probe: a 1.25 s gap costs nothing (it cost 122 s), a 1.5 s stall every 30 s gives an acknowledgement at 185 s (never), and with half the reports lost at random the mean wait is 218 s (959 s, and not within 30 minutes in 198 runs of 200).

**3. Jumps are taken off the rise.** For each lag, walking from the newest second with samples at or before the lag to now, what the lowest sample of a second rises above the one before, beyond 2.0 °C for each second between them, is summed as `jumps`, and a finding needs `rise - jumps - 2.0 × on-seconds >= 8`. The 2.0 is `DEGREES_PER_ON_SECOND`: the same statement, that a heater does not move the reading by more than 2 °C in a second, already made for commanded heat. Two steps of any size count for at most 4 °C, three for 6 °C.

- The reviewer offered two ways: treat such a second as unknown, or ask for the ramp at more than one place. Unknown seconds count as heater on, which allows 2 °C and so comes to the same thing for the jump's own second but also hides the second's reading from "now" and delays a real finding. A ramp test at more places has to allow for a rise that began anywhere in the lag, and each place is another two-level pattern to pass. Taking the surplus off needs no new constant.
- Against the data: the event of 2027-01-01 is found at the same report (7.6 s after the trip); over the whole 12.7 h of history the largest unexplained rise outside the event falls from 2.75 to 1.5 °C.
- What it costs: a boiler that really heats faster than 2 °C a second is counted at 2 °C a second, so it is found a few seconds later, not missed. Four or more upward steps that stay are still a finding; nothing tells those from a coarse ramp.
- `atRest` keeps the plain rise: a jump is a reason not to call the boiler at rest.

**5. An alarm that cannot be checked.** `Monitor` keeps the time of the last report that had a temperature sample (or of the restore at start). When that is 120 s past, `Status` has `canAcknowledge` and `unread`, and an acknowledgement is accepted. The cases: a controller that sends no diagnostics (the display could not have raised the alarm beside it, and cannot check it), a sensor in its error state (the controller will not heat), no link (nothing can be commanded). In each the refusal protected nothing and left erasing storage over USB as the only way out. The display says so instead of pretending to check ("checked", not "read": a controller without diagnostics still reports a temperature, which the panel shows): "The boiler cannot be checked. Acknowledge only if it has cooled."

- Considered: documenting the USB erase as the escape. It erases every setting and the pairing with it.
- Considered: counting seconds that cannot be judged toward the 120. One rule, but a display that had seen nothing would say "Checking that the boiler has stopped heating" and then accept, which is not true.
- Considered and tried: blindness as 120 s without a judged second. After a silence of 72 s or more the rule needs 48 s of readings before it has a verdict again, so the display would have said it cannot check a boiler whose readings were arriving. A sample, not a verdict, is what ends blindness.
- A boiler that heats while the display is blind is found again once reports return: the rule goes on after an acknowledgement.
- The time is compared by unsigned subtraction. A report that arrived up to a minute after the caller read the clock is treated as now. After 49.7 days without a sample the difference wraps and the escape is withheld for about three minutes.

**4. `v1` again.** A record describes itself: comment lines, a line of column names, rows. The five new columns are at the end of the row and named in that line. So the layout a `v1` reader knows is unchanged, and the first line stays `# gaggimate flight record v1`. The number is for a change such a reader would misread: a column removed, moved or given another meaning. This firmware goes on accepting any version number in that line, so a later one can be rolled back to it without losing records.

**6. The fault's words in every state.** `sys.s` and `sys.m` keep upstream's order (an update or an autotune is shown before an error). `sys.t` and `sys.d` are the boiler fault's title and detail whenever there is one. The banner goes by them; the touch panel already went by the fault.

## Upstream files edited

- `src/display/core/Controller.{h,cpp}`: storage asks `StoredAlarm` (replaces fork lines); `getSystemFaultTitle()`, and `getSystemStateDetail()` no longer looks at the state.
- `src/display/plugins/WebSocketHandler.cpp`: one more field, `sys.t`, beside the fork's `sys.d`.
- `src/display/ui/default/DefaultUI.cpp`: one more field copied into the panel's view.
- `web/src/services/ApiService.js`: keeps `sys.t` and `uh.u`.

Everything else is in files the fork added.

## Risks

- The blind acknowledgement is a way to clear the alarm without evidence. It needs two minutes with nothing judged, the two taps, and words that say what is not known.
- An alarm raised during an autotune does not stop the controller's autotune. Unchanged; the display has no command for it.

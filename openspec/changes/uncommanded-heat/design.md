## Context

The display gets a sensor report from the controller about every 250 ms. With the fork's controller firmware each carries diagnostics: the raw thermocouple sample, the setpoint, fault flags, a trip reason, and `heaterOnFraction`, the share of about the last second the firmware held the heater's pin on. `BoilerTelemetryPlugin::onReport` (comms task) already gives each report to the flight recorder and to the autotune start check. The controller trips at 170 °C raw and then refuses every command until it is powered off.

The evidence is the machine's own: flight record 10 (four reports a second, 120 s before the trip of 2027-01-01 to 180 s after) and the bridge's Prometheus history at one sample a second from 2026-12-31 17:43, 12.7 h with warm-ups, shots, a steam heat-up from the touch screen, restarts, and an evening of the thermocouple wiring being handled.

What that evidence shows about the boiler: heat reaches the sensor 7 to 12 s late; full power raises the reading by 1.1 to 1.3 °C/s; and after an abrupt cut the reading goes on climbing for about 20 s. On 2026-12-31 20:20 the display heated at full power for 12 s after a restart and went to standby: the reading rose 5.0 °C in the 5 s after the cut, 9.75 °C in 10 s and 15.5 °C in 20 s. In the event itself the command reached 0 at 26.6 s before the trip and the reading rose 3.9, 7.7, 11.5 and 15.3 °C at the same offsets: at or below that coast until about 6 s before the trip.

Two independent design opinions were taken, each given the data and the question but not the other's answer, and a third agent made the synthesis from both, replaying the claims it relied on. The constants below are the synthesis's; the one place where the implementation departs from it is marked. Figures marked (A) or (S) are from the first opinion's or the synthesis's own replays in Python; every other figure was measured with the compiled header.

## Goals / Non-Goals

**Goals:** no alarm in normal use, first; then find a heater that is on with nothing commanded as soon as the data allow, in every mode; say what to do in words that cannot be read as "restart"; keep the alarm until the owner has looked; keep the evidence.

**Non-Goals:** cut the power (firmware cannot: the switch is wired around the relay); change the controller or the protocol; warn before the trip at an event like 2027-01-01 (see the first decision).

## Decisions

**The rule cannot fire before the trip of 2027-01-01, and is not made to.** The brief asked for a finding well before the 170 °C trip on record 10. All three analyses found that impossible without alarms in normal use: until 6 s before the trip the climb is no larger than the recorded coast after 12 s of full power, with more commanded heat behind it (20.7 on-seconds in the 30 s before, against 11.2) (A). A rule of this kind with a shorter lag fires earlier and falsely: with a 10 s lag it fires 4.2 s before the trip, and the labelled-normal coast of 20:20 then reaches 6.4 °C of an 8 °C threshold while the unlabelled episode of 06:38 fires (A). The orchestrator withdrew the requirement when shown this. At such an event the trip's own message, reworded by this change, is what tells the owner what to do; the alarm follows 7.6 s later and adds the diagnosis, the latch and the record.

**What is compared.** The raw sample, not the published temperature: the controller filters that (0.2 of each new sample), which turns a step of the sensor into a ramp, and a prototype on the filtered value fired at 2026-12-31 22:17:43 while the wiring was being handled. The history is kept by the second, 90 of them: lowest and highest sample and the highest on-fraction reported in each. Keeping it by the second makes the verdict independent of the report rate (4 a second on the machine, 10 in the simulator, 1 in the replayed history).

**The rule.** now is the lowest sample of the last 3 whole seconds; for a lag W, old is the highest sample from W back to 90 s; the unexplained rise is now − old − 2.0 °C × the commanded on-seconds of the last W + 20 s. A finding needs 8.0 °C of it, and a ramp: the 3 seconds that begin W/2 back each at least 2.0 °C above old and 2.0 °C below now.

- *Allowance instead of a quiet gate.* One opinion required the heater to have been commanded off (at most 0.5 on-seconds in 35 s) before it judged at all. While a temperature is held the regulator trickles 3 to 13 % duty, so that gate waits for the trickle to leave its window: 20 to 33 s in the synthetic case, against 16 to 18 s for an allowance (S), which charges the trickle what it is worth and no more.
- *2.0 °C a second, over W + 20 s.* The recorded cuts deliver at most 1.63 °C for a second of full power and stop rising within 20 s (24 s in the unlabelled episode). An allowance of 1.0 °C fires falsely at 2026-12-31 20:17:22; 1.25 is clean. A 10 s coast fires on the unlabelled episode; 15 s is clean; 30 s loses the first rise of record 10 (S).
- *8 °C.* The largest unexplained rise in the 45,636 judged seconds of normal use is 2.75 °C (2026-12-31 21:56:50, standby, two sensor steps, and not a ramp): the threshold is 2.9 times that. Record 10 peaks at 11.2 °C on its first rise (1.4 times the threshold) and 15.0 °C on its second. A lower threshold fires sooner (3.5 °C at a 15 s lag, an earlier prototype: 4.6 s after the trip instead of 7.6) with less room above normal use (2.0 times); the orchestrator's rule is that no false alarm comes first.
- *Two lags, 20 and 45 s.* A relay with one of its two elements shorted heats at about half power. At 0.35 to 0.45 °C/s the 20 s lag never sees 8 °C; the 45 s lag finds it in 30 to 31 s from standby. Down to 0.2 °C/s is found (43 s); 0.15 °C/s and slower never is.
- *The ramp test instead of a step veto.* A thermocouple that jumps 10 °C and stays has risen 10 °C with nothing commanded. One opinion vetoed rises faster than 3 °C/s between the means of neighbouring seconds, which depends on the report rate (a step landing mid-second halves the mean's jump). Asking for readings in between at the half-way point does not, and rejected every step tried.

**What the display does not know is heater on.** A second with no report, a report with no diagnostics, and every second before the first report are charged as full power. So a stock controller can never raise the alarm, a dropped link delays a finding and cannot cause one, and a display that starts beside a heating boiler needs 37 to 39 s (S). Fault value 1 (a read failed in the last 5 s) leaves the newest sample good, so it does not hide the reading; nor does 4, or the alarm would be blind after a trip, which is when the event's second climb happened. One opinion reset the whole history on flag 1; the synthesis dropped that.

**Measured against the data** (the compiled header, by a replay tool outside the repository, and by `test/test_uncommanded_heat` for the episodes kept as test data):

| Replayed | Result |
|---|---|
| Flight record 10, 4 Hz | Largest unexplained rise before the trip 1.26 °C. Found 7.58 s after the trip at 175.0 °C raw, and again from 77.7 s, in the second climb |
| The same event at 1 Hz | Found 06:00:44, 7 s after the trip |
| 12.7 h of history outside the event | No finding. Largest 2.75 °C |
| Bench board with no thermocouple (record 8) | No samples, no verdict |
| Synthetic, 1 °C/s from rest in standby | Found after 15 s, 15 °C up, at 1, 4 and 10 reports a second alike |
| Synthetic, 1 °C/s while holding 101 °C on 8 % duty | Found after 16 s at 117 °C raw, 53 °C below the trip |
| Synthetic, 0.35 °C/s from rest | Found after 31 s |
| Synthetic, 1 °C/s after cooling at 0.2 °C/s (0.4 °C/s) | Found after 28 s (37 s) |

**The alarm latches and the display stops commanding heat.** `Controller` owns an `uncommanded_heat::Monitor`. While it is latched `isErrorState()` is true, which already refuses processes and autotune and forces the standby screen; `updateControl()` sends both setpoints as 0; `setMode()` keeps standby. That is all the display can do: it is the controller's relay that is being bypassed. The display refuses to command heat so that the firmware adds nothing to a boiler it cannot account for, and so that the owner has to look before the machine is used again.

**Nothing but an acknowledgement clears it**, and the alarm is stored (`UncommandedHeatStore`, NVS namespace `gm_heat`, apart from the settings so that neither the settings API nor an import can clear it). The fault is wiring: it is still there when the boiler is cold and after every restart, and a restart is exactly what the owner did on 2026-12-27. The store is written from the loop task, which compares what is stored with what is, so a failed write is retried and no other task touches NVS. If the store cannot be read the display starts without the alarm: a display that cannot start is worse.

**An acknowledgement needs 120 s at rest.** At rest is: now at most 1.0 °C above the highest sample of 45 to 90 s ago. In record 10 the boiler paused for 39 s between its climbs with the switch still on; one opinion's hold of 30 s would have accepted an acknowledgement 20 s before the switch went off (S). With 120 s the record can never be acknowledged, and in the 1 Hz history the alarm becomes acknowledgeable at 06:04:19, 152 s after the switch went off. After a restart the display needs 45 s of history, 3 s of now and the 120 s, about 170 s; the panel says it is checking. *Departure from the synthesis:* it asked for all 90 seconds of the window to have samples. A missing old sample can only lower the highest old sample and so enlarge the rise, that is err towards refusing, so the implementation asks for the 3 seconds of now and at least one sample from 45 s back. A second with no report still breaks the run of 120.

**Acknowledged from the touch screen or the web UI.** One opinion allowed the touch screen only, so that the owner is at the machine. The headless build has no screen, and one rule for both builds is simpler than two. Both ask twice (two taps within 4 s; a second click).

**One text for the alarm.** It was drafted as two, "is heating" and "did heat". After a restart nothing is known of the boiler for a minute, and "the boiler is heating" on a cold machine the next morning would be false. The text is true in every state, and the line under the button carries the state. The synthesis did not cover the words.

**The words live in one header.** `BoilerFault.h` returns title and detail for the alarm and for the controller's trip by reason. The touch screen's panel, the standby label, `sys.m` and `sys.d`, and through them the web UI's banner and the bridge's log all show those strings. English only, as every message from the display already is; the web UI's banner prints what the display sends and adds only its button's captions, in English like the pairing dialog.

**The panel is built in code on LVGL's top layer** (`BoilerFaultOverlay`), like `PairingOverlay`: the generated EEZ screens are not edited, and it shows over any screen. It is drawn as often as a running process so that its temperature and countdown move.

**One record for each raising of the alarm.** A record is started when the alarm is raised, not at every finding while it is up: a boiler that climbs again an hour later under a latched alarm would otherwise push the record of the first event out (four are kept). If the controller trips during such a climb, that starts a record as before.

**Flight record format 2.** Five columns are appended, so a reader of v1 that takes columns by position still reads the first twelve. `holdsRecord` accepted only the exact v1 line, which would have made this firmware delete the records already on the display, record 10 among them, at its first start; it now accepts any version number.

**Switch inputs.** The display had the button events but kept no state. `Controller` now keeps the last reported state of inputs 0 (brew) and 1 (steam), unknown from each connect until the first report, because the controller sends a switch only when it changes. A steam switch that was already on when the link came up therefore shows as unknown, which is honest but not enough for this fault; reporting the states at connect needs the controller and is proposed separately.

## Upstream files edited, and why a new file could not hold it

- `src/display/core/Controller.h`, `.cpp`: the monitor has to be asked where heat is commanded (`updateControl`, `setMode`) and where the error state is defined; the switch inputs are set in the comms callbacks registered there. The rule, the words and the store are in new files.
- `src/display/plugins/WebSocketHandler.cpp`: two lines in the `sys` object (`c` from the display's code when its alarm is up; `d`). Everything else goes through the plugin hooks.
- `src/display/ui/default/DefaultUI.h`, `.cpp`: one call in the render loop, the render interval and the standby dimming ask whether the panel shows; the panel is a new file.
- `web/src/index.jsx` (mounts the banner), `web/src/services/ApiService.js` (keeps `sys.d`, `uh`, `io`), `web/src/utils/metricDefinitions.js` and the eight catalogues (the tile's label).
- `docs/websocket-api.yaml`: `sys.c` and `sys.d`.
- `sim/comms/MockController.{h,cpp}`, `sim/comms/GaggiMateClient.{h,cpp}`, `sim/README.md`: the mock boiler can heat uncommanded; its on-fraction is what a controller would command, not a share of a model that no heater follows; and it heats no faster than 1.2 °C/s. It followed its setpoint at up to 6 °C/s, three times the rule's allowance, so with diagnostics on, its own heating raised the alarm.
- `platformio.ini`: the suite's line in the comment.

## Risks / Trade-offs

- **A false alarm stops the machine until someone acknowledges it.** The margin is 2.9 times over 12.7 h of one machine's use, which does not include milk steaming, descaling, a flush after steam or a refill of a hot boiler. A refill cools; steam use cools. What could look like uncommanded heat is heat the display did not see commanded: if the controller's on-fraction under-reported, the alarm would fire. The on-fraction is measured at the pin writes, so it would take a controller bug. If one appears, it is acknowledged in two minutes, and the record written for it says why it fired.
- **The allowance blinds the rule for up to 65 s after commanded heat.** A switch flipped while the heater is at full power is not found until the command has been 0 for some 20 s: the 2027-01-01 case. The controller's trip covers that case.
- **A boiler that heats faster than 2 °C for a second of commanded power raises the alarm under its own heater.** The machine's boiler manages 1.1 to 1.3 °C/s when full. A boiler with little or no water in it would heat faster, and the alarm would then say the heater is not obeying when it is. The display stops commanding heat, which is the right thing to do with a dry boiler; the words would be wrong. Not in the data.
- **A boiler that was cooling is found later.** The rise is measured from the hottest reading of the last 90 s, which is what keeps a reading that dips and returns from being a rise. The machine cools by 0.2 °C/s from brew temperature and 0.4 °C/s from 190 °C, so a heater that comes on just after the machine was switched to standby is found after about 28 s instead of 15, 28 °C above where the climb began.
- **The constants rest on three recorded cuts and one fault.** The synthetic cases are straight lines. Worth recording on the machine when the wiring is understood: a deliberate cut after 30 s and 60 s of full power, and milk steaming.
- **Standby is covered by the second climb of record 10 and a synthetic ramp only.**
- **A reading that sits 10 °C low for over a minute and returns over 5 s or more would fire** (synthetic). Returns within 4 s did not. The handling of 2026-12-31 was steps, not slow returns.
- **A boiler held flat by an open steam valve while still powered could pass the 120 s.** Not in the data. The alarm would be raised again when the valve closes and the boiler climbs.
- **The switch state is unknown until the switch moves.** See above.
- **The bridge** stores flight records without reading them; one test of its simulator pins `v1` and needs `v2`. It ignores status fields it does not know, so `io`, `uh` and `sys.d` need an exporter change there to reach Prometheus; `sys.c` 100 and the message reach its log as they are.
- **`machineTemperatureFault` in `web/src/utils/machineProfiles.js`** still ends "Restart the controller and retry Apply Preset" when error 4 follows applying a machine preset. It is upstream's, translated in eight catalogues, and in that flow error 4 is almost always a sensor type just changed. Left as it is; the banner with the display's own words now shows above it.

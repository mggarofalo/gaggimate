# uncommanded-heat Specification

## Purpose

Defines how the display notices a boiler that heats although the heater is commanded off, and what it does then. Upstream has nothing of the kind: its only answer to a hot boiler is the controller's trip, shown as "Temperature error, restart...". On 2027-01-01 the machine's steam switch fed mains to the heating element around the relay and the boiler reached 195 °C with the controller tripped. Firmware cannot cut that power. In the fork the display finds the rise from the controller's reports, raises an alarm of its own (error 100, "Heater is not obeying") on the touch screen, the web UI and the status frame, stores it across restarts, commands no heat until the owner acknowledges it with the boiler at rest, and words the controller's trip by its reason. The rule does not warn before the trip when the heater was commanded at full power until shortly before it: a coasting boiler and a powered one read the same for about 20 s.

## Requirements

### Requirement: The display judges each second whether the boiler heats uncommanded
Once for every second in which a sensor report arrived, the display SHALL judge whether the brew boiler is being heated although the heater is commanded off, from the last 90 whole seconds of raw temperature samples and heater on-fractions in the controller's diagnostics. The rule is `uncommanded_heat::Detector` in `src/display/core/UncommandedHeat.h`. It does not use the mode, the setpoint, the published temperature or whether the controller has tripped.

#### Scenario: The event of 2027-01-01
- **WHEN** flight record 10 is replayed, in which the command is 0 from 27 s before the controller's trip and the boiler climbs from 170 to 180 °C, pauses, and climbs to 195 °C
- **THEN** there is no finding before the trip, a finding between 6 and 9 s after it, and a finding again during the second climb

#### Scenario: Normal use
- **WHEN** the machine's recorded warm-up to brew temperature, steam heat-up, shots and temperature holds are replayed
- **THEN** there is no finding, and the rise less its allowance never passes 3 °C

#### Scenario: Report rate
- **WHEN** the same boiler is reported 1, 4 or 10 times a second
- **THEN** the finding holds within 3 s of the same moment

### Requirement: A finding is a rise of 8 °C that the commanded heat does not explain
Let now be the lowest sample of the last 3 whole seconds and, for a lag of 20 s or of 45 s, old the highest sample from the lag back to 90 s. A finding SHALL need, at either lag, that now minus old, less 2.0 °C for each second the heater was commanded on in the last lag + 20 seconds, is at least 8.0 °C. A second's command is the highest on-fraction reported in it.

#### Scenario: Heater on in standby
- **WHEN** the boiler has been at rest with nothing commanded for two minutes and then rises by 1 °C a second with nothing commanded
- **THEN** the finding holds within 20 s

#### Scenario: Heater on in a boiler that was cooling
- **WHEN** the boiler has been cooling by 0.2 °C a second with nothing commanded and then rises by 1 °C a second
- **THEN** the finding holds within 30 s: the boiler first has to pass the hottest reading of the last 90 s

#### Scenario: Heater on at part power
- **WHEN** the boiler has been at rest with nothing commanded and then rises by 0.35 °C a second with nothing commanded
- **THEN** the finding holds within 40 s, at the 45 s lag

#### Scenario: Heater on while a temperature is held
- **WHEN** the boiler is held at temperature on 8 % duty, then rises by 1 °C a second and the command falls to 0 within 4 s
- **THEN** the finding holds within 25 s

#### Scenario: Coasting after commanded heat
- **WHEN** the heater was commanded at full power for 12 s and then off, and the reading climbs 15 °C in the next 20 s
- **THEN** there is no finding

#### Scenario: Slow drift
- **WHEN** the boiler rises by 0.1 °C a second with nothing commanded
- **THEN** there is no finding

### Requirement: A finding needs a ramp
A finding SHALL also need each of the 3 seconds that begin half the lag back (10 s or 22 s) to have samples, all at least 2.0 °C above old and at least 2.0 °C below now. A step of the sensor is therefore not a finding.

#### Scenario: A step of the sensor
- **WHEN** the reading jumps 12 °C within a second and stays there, with nothing commanded
- **THEN** there is no finding

#### Scenario: A jump and back
- **WHEN** the reading jumps 15 °C for 10 s and returns, with nothing commanded
- **THEN** there is no finding

### Requirement: What the display does not know counts as heater on
A second with no sensor report, or whose reports carried no diagnostics or an on-fraction that is not a number, SHALL count as one second of the heater commanded on. So does every second before the first report. After 90 s without a report, and when the display's millisecond clock wraps, the history starts again from nothing.

#### Scenario: Stock controller
- **WHEN** the controller sends no diagnostics and the boiler rises by 1 °C a second
- **THEN** there is never a finding

#### Scenario: Display starts beside a heating boiler
- **WHEN** the first report arrives while the boiler rises by 1 °C a second with nothing commanded
- **THEN** there is no finding in the first 30 s and one within 45 s

#### Scenario: Link drops for six seconds
- **WHEN** no report arrives for 6 s while the boiler rises with nothing commanded
- **THEN** those seconds are allowed 12 °C, and the finding holds later, not never

### Requirement: A temperature sample needs a working sensor
A report SHALL give a temperature sample only when it carries diagnostics, fault value 2 (sensor error) is clear and the raw sample is a finite number above 0. Fault values 1 (failed reads lately) and 4 (the over-temperature latch) do not remove the sample. A rule that lacks the samples it names gives no finding.

#### Scenario: No thermocouple
- **WHEN** the reports carry fault value 2 or a raw sample of 0
- **THEN** there is never a finding

#### Scenario: Tripped controller
- **WHEN** the reports carry fault value 4 and the boiler rises by 1 °C a second with nothing commanded
- **THEN** the finding holds

### Requirement: A finding raises an alarm
The first finding while no alarm is up SHALL raise the uncommanded-heat alarm (`uncommanded_heat::Monitor`; the display's error code for it is 100). When it is raised the display SHALL stop any running process, go to standby, tell its plugins of an error and start a flight record. Further findings while the alarm is up change nothing.

#### Scenario: Raised while brewing
- **WHEN** the alarm is raised during a shot
- **THEN** the shot is stopped, the mode is standby and a flight record with `error=100` is started

#### Scenario: Further findings
- **WHEN** the alarm is up and the rule finds uncommanded heat again
- **THEN** the alarm stays up, the plugins are not told again and no second record is started

### Requirement: The display commands no heat while the alarm is up
While the alarm is up the display SHALL send the controller a setpoint of 0 for the brew boiler and for the steam boiler, SHALL stay in standby whatever mode is asked for, SHALL start no process and no autotune, and SHALL report itself in its error state.

#### Scenario: Mode change asked for
- **WHEN** the alarm is up and brew mode is asked for from the touch screen, the web UI or a button
- **THEN** the mode stays standby and the controller is sent setpoint 0

#### Scenario: Start asked for
- **WHEN** the alarm is up and a shot or an autotune is asked for
- **THEN** none starts

### Requirement: The alarm survives a restart
The display SHALL store the alarm in non-volatile storage, in a namespace of its own (`gm_heat`) that the settings API neither reads nor writes, when it is raised and when it is acknowledged, and SHALL restore it at start before it commands anything. A write that fails SHALL be tried again every 5 s. When the store cannot be read the display starts without the alarm.

#### Scenario: Restart with the alarm up
- **WHEN** the alarm is up and the display restarts
- **THEN** the alarm is up after the start, the display is in standby and commands no heat, and no second flight record is written

#### Scenario: Storage fails when the alarm is raised
- **WHEN** the write fails when the alarm is raised and storage works again later
- **THEN** the alarm is up at once, and is stored within 5 s of storage working

### Requirement: Only an acknowledgement clears the alarm
The alarm SHALL be cleared only by an acknowledgement. Time, cooling, a mode change, a restart and the controller's own state do not clear it. After an acknowledgement the rule goes on, and a finding raises the alarm again.

#### Scenario: Boiler long cold
- **WHEN** the alarm was raised yesterday and the boiler is cold
- **THEN** the alarm is up and the display commands no heat

#### Scenario: Acknowledged, then heated again
- **WHEN** the alarm was acknowledged and the boiler again rises with nothing commanded
- **THEN** the alarm is raised again

### Requirement: An acknowledgement needs the boiler at rest for two minutes
An acknowledgement SHALL be refused unless the boiler has been at rest for 120 seconds in a row and a sensor report arrived in the last 3 s. The boiler is at rest in a second when the rule has its samples and now is at most 1.0 °C above the highest sample from 45 s back to 90 s. A second without those samples is not at rest.

#### Scenario: Boiler still heating
- **WHEN** the alarm is up and the boiler is rising
- **THEN** an acknowledgement is refused and the alarm stays up

#### Scenario: The pause in the event of 2027-01-01
- **WHEN** flight record 10 is replayed, in which the boiler pauses for 39 s between its two climbs with the steam switch still on
- **THEN** the alarm can at no time in the record be acknowledged

#### Scenario: At rest for two minutes
- **WHEN** the boiler has been at rest for 120 s with reports arriving
- **THEN** an acknowledgement clears the alarm, and the display commands heat again when asked

#### Scenario: After a restart
- **WHEN** the display restarts with the alarm up and the boiler is cold and at rest
- **THEN** the alarm can be acknowledged from about 170 s after the first report and not before

#### Scenario: Reports stop
- **WHEN** the boiler has been at rest for 120 s and no report has arrived for more than 3 s
- **THEN** an acknowledgement is refused

#### Scenario: A second without a report
- **WHEN** the boiler has been at rest for 120 s and then no report arrives for 2 s
- **THEN** the 120 s start again

### Requirement: The touch screen and the web UI acknowledge the alarm
The touch screen SHALL acknowledge with its panel's button, tapped twice within 4 s. The web UI SHALL acknowledge with the request `req:boiler-fault:ack` on `/ws`, which the display answers `res:boiler-fault:ack` with `success` and, when that is false, `reason`: `notAtRest`, or `notLatched` when no alarm is up. On a display without a screen the web UI is the only way.

#### Scenario: One tap
- **WHEN** the alarm can be acknowledged and the button is tapped once
- **THEN** the button reads "Confirm", the alarm stays up, and the button goes back after 4 s

#### Scenario: Refused over the web socket
- **WHEN** the boiler is rising and `req:boiler-fault:ack` arrives
- **THEN** the answer is `success` false with reason `notAtRest`

#### Scenario: Accepted over the web socket
- **WHEN** the boiler has been at rest for 120 s and `req:boiler-fault:ack` arrives
- **THEN** the answer is `success` true and the alarm is cleared

### Requirement: The alarm says what happened and what to do
While the alarm is up the display's system state SHALL be `error` with the message "Heater is not obeying" and a detail that says the boiler heated while the heater was commanded off, to turn the steam switch off, to unplug the machine if the temperature keeps rising, not to restart it to try again, and that heating stays off until the alarm is acknowledged. It shows these in preference to the controller's own error. The words are in `src/display/core/BoilerFault.h`, for every surface.

#### Scenario: The detail
- **WHEN** the alarm is up
- **THEN** the detail is "The boiler heated while the heater was commanded off. Turn the steam switch off. Unplug the machine if the temperature keeps rising. Do not restart it to try again. Heating stays off until you acknowledge this."

#### Scenario: Alarm and trip together
- **WHEN** the alarm is up and the controller reports error 4
- **THEN** the message stays "Heater is not obeying"

### Requirement: The touch screen shows a boiler fault on a panel
The touch screen SHALL show a boiler fault (the alarm, or the controller's thermal error) on a panel that covers the screen, with the message, the detail and the boiler temperature. For the alarm it has the button that acknowledges it and, while the alarm cannot be acknowledged, the line "Checking that the boiler has stopped heating", with the seconds left once the boiler is at rest. While the panel shows, the screen is not dimmed.

#### Scenario: Alarm raised
- **WHEN** the alarm is raised
- **THEN** the panel shows the message, the detail, the temperature and a disabled button

#### Scenario: At rest, counting
- **WHEN** the alarm is up and the boiler has been at rest for 30 s
- **THEN** the panel says "Checking that the boiler has stopped heating: 90 s"

### Requirement: The status frames carry the alarm
While the alarm is up the slow `evt:status` frame on `/ws` SHALL carry `sys.s` `error`, `sys.c` 100, the message as `sys.m` and the detail as `sys.d`. The fast frame SHALL carry an object `uh` while the alarm is up and not otherwise: `ack`, 1 when the alarm can be acknowledged now, and `w`, the seconds until it can be once the boiler is at rest, 0 before that. `sys.d` is empty when the display has no instructions for its state.

#### Scenario: Alarm up, boiler rising
- **WHEN** the alarm is up and the boiler is rising
- **THEN** `sys.c` is 100 and `uh` is `{"ack":0,"w":0}`

#### Scenario: No alarm
- **WHEN** no alarm is up
- **THEN** the fast frame has no `uh`

### Requirement: The web UI shows a boiler fault on every page
The web UI SHALL show a boiler fault in a banner on every page, with the display's message and detail and the boiler temperature. For the alarm the banner has a button that acknowledges it after a second click to confirm, disabled while the display says the alarm cannot be acknowledged, and the banner SHALL say so when the display refuses.

#### Scenario: Alarm up
- **WHEN** the status frames carry `sys.c` 100 with a message and a detail
- **THEN** every page shows the banner with them and the Acknowledge button

#### Scenario: Another error
- **WHEN** the system state is an error for which the display sends no detail
- **THEN** there is no banner

### Requirement: The thermal trip does not tell the owner to restart
When the controller's thermal error (error 4) is held and no alarm is up, the display's message and detail SHALL be chosen by the trip reason in the controller's diagnostics, and none SHALL tell the owner to restart and retry: upstream's "Temperature error, restart..." is no longer shown. The panel and the banner show them without a button, because a trip ends when the machine is restarted. `sys.c` stays 4.

#### Scenario: Over-temperature trip
- **WHEN** the controller reports error 4 and its diagnostics give trip reason 1
- **THEN** the message is "Boiler over temperature" and the detail is "The controller has shut the heater off. Turn the steam switch off. Unplug the machine if the temperature keeps rising. Do not restart it to try again: find the cause first."

#### Scenario: Stock controller trips
- **WHEN** the controller reports error 4 and sends no diagnostics
- **THEN** the message is "Boiler over temperature"

#### Scenario: Sensor fault
- **WHEN** the controller reports error 4 and its diagnostics give trip reason 2
- **THEN** the message is "Temperature sensor error" and the detail does not mention the steam switch

#### Scenario: Autotune abort
- **WHEN** the controller reports error 4 and its diagnostics give trip reason 3
- **THEN** the message is "Autotune stopped: boiler too hot"

#### Scenario: Acknowledgement asked for a trip
- **WHEN** only error 4 is held and `req:boiler-fault:ack` arrives
- **THEN** the answer is `success` false with reason `notLatched` and nothing changes

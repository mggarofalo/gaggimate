## MODIFIED Requirements

### Requirement: A finding is a rise of 8 °C that the commanded heat does not explain
Let now be the lowest sample of the last 3 whole seconds and, for a lag of 20 s or of 45 s, old the highest sample from the lag back to 90 s. A finding SHALL need, at either lag, that now minus old, less the jumps of the sensor since the lag and less 2.0 °C for each second the heater was commanded on in the last lag + 20 seconds, is at least 8.0 °C. A second's command is the highest on-fraction reported in it.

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

### Requirement: The alarm survives a restart
The display SHALL store the alarm in non-volatile storage, in a namespace of its own (`gm_heat`) that the settings API neither reads nor writes, when it is raised and when it is acknowledged, and SHALL restore it at start before it commands anything. A write that fails SHALL be tried again every 5 s. Neither the first write nor a retry depends on how long the display has been up. When the store cannot be read the display starts without the alarm.

#### Scenario: Restart with the alarm up
- **WHEN** the alarm is up and the display restarts
- **THEN** the alarm is up after the start, the display is in standby and commands no heat, and no second flight record is written

#### Scenario: Storage fails when the alarm is raised
- **WHEN** the write fails when the alarm is raised and storage works again later
- **THEN** the alarm is up at once, and is stored within 5 s of storage working

#### Scenario: Raised after 30 days of uptime
- **WHEN** the display has been up for 30 days and the alarm is raised
- **THEN** it is written to storage at once, as on the first day

#### Scenario: A retry across the clock's wrap
- **WHEN** a write fails 2 s before the millisecond clock wraps
- **THEN** it is tried again 3 s after the wrap

### Requirement: An acknowledgement needs the boiler at rest for two minutes
An acknowledgement SHALL be refused unless the display has judged the boiler at rest in 120 seconds with none between them in which it judged otherwise, and a sensor report arrived in the last 3 s. The boiler is at rest in a second when the rule has its samples and now is at most 1.0 °C above the highest sample from 45 s back to 90 s. A second without those samples is not judged: it neither counts nor starts the count again. A silence that empties the history does.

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
- **WHEN** the boiler has been at rest for 120 s and then no report arrives for 1.25 s
- **THEN** the alarm can be acknowledged as soon as reports arrive again

#### Scenario: A second of failed reads
- **WHEN** the boiler has been at rest for 60 s, every read fails for one second, and the boiler stays at rest
- **THEN** the count goes on from 60 once the rule has its samples again

#### Scenario: A link that stalls every half minute
- **WHEN** the boiler is at rest and no report arrives for 1.5 s in every 30 s
- **THEN** the alarm can be acknowledged within 200 s of the first report

#### Scenario: The boiler rose during a gap
- **WHEN** the boiler has been at rest for 100 s, no report arrives for 10 s, and the boiler is 5 °C hotter when they return
- **THEN** the count starts again from 0

#### Scenario: A silence longer than the history
- **WHEN** the boiler has been at rest for 100 s and no report arrives for 95 s
- **THEN** the count starts again from 0 when reports return

### Requirement: The touch screen shows a boiler fault on a panel
The touch screen SHALL show a boiler fault (the alarm, or the controller's thermal error) on a panel that covers the screen, with the message, the detail and the boiler temperature. For the alarm it has the button that acknowledges it and, while the alarm cannot be acknowledged, the line "Checking that the boiler has stopped heating", with the seconds left once the boiler is at rest. While the panel shows, the screen is not dimmed.

#### Scenario: Alarm raised
- **WHEN** the alarm is raised
- **THEN** the panel shows the message, the detail, the temperature and a disabled button

#### Scenario: At rest, counting
- **WHEN** the alarm is up and the boiler has been at rest for 30 s
- **THEN** the panel says "Checking that the boiler has stopped heating: 90 s"

#### Scenario: The boiler cannot be checked
- **WHEN** the alarm is up and no report has given a temperature sample for 120 s
- **THEN** the button is enabled and the panel says "The boiler cannot be checked. Acknowledge only if it has cooled."

### Requirement: The status frames carry the alarm
While the alarm is up the slow `evt:status` frame on `/ws` SHALL carry `sys.c` 100. The fast frame SHALL carry an object `uh` while the alarm is up and not otherwise: `ack`, 1 when the alarm can be acknowledged now; `w`, the seconds until it can be once the boiler is at rest, 0 before that; and `u`, 1 when it can be acknowledged only because the boiler cannot be checked.

#### Scenario: Alarm up, boiler rising
- **WHEN** the alarm is up and the boiler is rising
- **THEN** `sys.c` is 100 and `uh` is `{"ack":0,"w":0,"u":0}`

#### Scenario: No alarm
- **WHEN** no alarm is up
- **THEN** the fast frame has no `uh`

#### Scenario: Alarm up beside a controller that sends no diagnostics
- **WHEN** the alarm was restored at start and 120 s have passed with no temperature sample
- **THEN** `uh` is `{"ack":1,"w":0,"u":1}`

### Requirement: The web UI shows a boiler fault on every page
The web UI SHALL show a boiler fault in a banner on every page whenever the status frame carries a fault's title and detail (`sys.t`, `sys.d`), whatever the system state, with those words and the boiler temperature. For the alarm the banner has a button that acknowledges it after a second click to confirm, disabled while the display says the alarm cannot be acknowledged, and the banner SHALL say so when the display refuses.

#### Scenario: Alarm up
- **WHEN** the status frames carry `sys.c` 100 with a fault's title and detail
- **THEN** every page shows the banner with them and the Acknowledge button

#### Scenario: Another error
- **WHEN** the system state is an error for which the display sends no fault
- **THEN** there is no banner

#### Scenario: Alarm up during an update
- **WHEN** the system state is `updating` and the status frame carries `sys.c` 100 with the fault's title and detail
- **THEN** the banner shows

#### Scenario: The boiler cannot be checked
- **WHEN** `uh` is `{"ack":1,"w":0,"u":1}`
- **THEN** the button is enabled and the banner says "The boiler cannot be checked. Acknowledge only if it has cooled."

## ADDED Requirements

### Requirement: A rise faster than a heater makes is a jump of the sensor
From the newest second with samples at or before the lag up to now, the display SHALL compare the lowest sample of each second that has samples with that of the one before it. What it rose beyond 2.0 °C for each second between the two is a jump of the sensor and SHALL be taken off the rise a finding is judged by. A heater at full power moves this boiler's reading by 1.1 to 1.3 °C a second. The rise that "at rest" is judged by keeps its jumps.

#### Scenario: Two steps
- **WHEN** the boiler is at rest with nothing commanded and the reading steps up by 4 °C and, 5 s later, by 4 °C more, and stays
- **THEN** there is no finding: the steps count for 4 °C

#### Scenario: Steps of any size and spacing
- **WHEN** the reading steps up twice, by 2 and 6, 5 and 5 or 6 and 6 °C, from 5 to 40 s apart
- **THEN** there is no finding

#### Scenario: Three steps
- **WHEN** the reading steps up by 3 °C three times, 12 s apart
- **THEN** there is no finding

#### Scenario: A ramp is not a jump
- **WHEN** the boiler rises by 1 °C a second with nothing commanded
- **THEN** nothing is taken off, and the finding holds at the same second as without this rule

#### Scenario: A boiler that heats very fast
- **WHEN** the boiler rises by 4 °C a second with nothing commanded
- **THEN** the finding still holds, within 20 s

### Requirement: An alarm the display cannot check can be acknowledged
When the alarm is up and no report has given a temperature sample for 120 s on end, counted from the last such report or from the alarm's restore at start, an acknowledgement SHALL be accepted without the boiler shown at rest. There is no sample without a link, beside a controller that sends no diagnostics, or with the sensor in its error state. One sample ends this, and the count of seconds at rest then decides again.

#### Scenario: Controller without diagnostics
- **WHEN** the display starts with the alarm stored, beside a controller that sends no diagnostics
- **THEN** an acknowledgement is refused for the first 120 s and accepted after them

#### Scenario: No link
- **WHEN** the alarm is up and no report has arrived for 120 s
- **THEN** an acknowledgement is accepted

#### Scenario: Readings return
- **WHEN** no report has given a sample for 200 s and then one does
- **THEN** an acknowledgement again needs the boiler at rest for 120 judged seconds

#### Scenario: Readings return after a long silence
- **WHEN** no report arrived for 95 s and reports with samples have arrived for 30 s since
- **THEN** the display does not say the boiler cannot be checked, though the rule has no verdict yet

#### Scenario: Blind for a month
- **WHEN** no report has given a sample for 30 days
- **THEN** an acknowledgement is accepted, as after two minutes

#### Scenario: A short gap is not blindness
- **WHEN** the boiler is rising and no report arrives for 10 s
- **THEN** an acknowledgement is refused

### Requirement: The status frame carries a boiler fault's words in every state
The slow `evt:status` frame SHALL carry the title and the detail of a boiler fault (the alarm, or the controller's thermal error) as `sys.t` and `sys.d` whenever there is one, and both empty when there is none. They do not depend on the system state: during an update or an autotune `sys.s` and `sys.m` describe that, as upstream orders them, and the fault is still told. In the error state `sys.m` is the same as `sys.t`.

#### Scenario: Alarm up
- **WHEN** the alarm is up and nothing else is going on
- **THEN** `sys.s` is `error`, and `sys.m` and `sys.t` are "Heater is not obeying"

#### Scenario: Alarm up during an update
- **WHEN** the alarm is up and the display is updating
- **THEN** `sys.s` is `updating`, `sys.t` is "Heater is not obeying" and `sys.d` is the alarm's detail

#### Scenario: No fault
- **WHEN** there is no boiler fault
- **THEN** `sys.t` and `sys.d` are empty

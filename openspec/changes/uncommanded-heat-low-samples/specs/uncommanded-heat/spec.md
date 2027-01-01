## MODIFIED Requirements

### Requirement: A rise faster than a heater makes is a jump of the sensor
From the lag up to now the display SHALL keep the highest level the reading has reached, starting from the highest of the lowest samples of the three seconds that end at the lag. What a second's lowest sample stands above that level, beyond 2.0 °C for each second since the reading was last at it, is a jump of the sensor and SHALL be taken off the rise a finding is judged by. The rise that "at rest" is judged by keeps its jumps.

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

### Requirement: An acknowledgement needs the boiler at rest for two minutes
An acknowledgement SHALL be refused unless the display has judged the boiler at rest in 120 seconds with none between them in which it judged otherwise, and a sensor report arrived in the last 3 s. The boiler is at rest in a second when the rule has its samples and now is at most 1.0 °C above the highest sample from 45 s back to 90 s. A second without those samples is not judged: it neither counts nor starts the count again.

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

#### Scenario: Between the two taps
- **WHEN** the boiler cannot be checked and the button has been tapped once
- **THEN** the panel says "The boiler cannot be checked. Tap again only if it has cooled."

## ADDED Requirements

### Requirement: A reading below the level it has reached is not a new level
A second whose lowest sample is more than 1.0 °C below the level SHALL change neither the level nor the second the reading was last at it: like a second without a sample it is allowed 2.0 °C, because a heater could have been heating behind a sensor that read low. A second within 1.0 °C of the level is at it, which is the sensor's own wobble, and the level then becomes the higher of the two. So a sample that reads low earns nothing when the reading comes back.

#### Scenario: The event of 2027-01-01 with samples that read low
- **WHEN** flight record 10 is replayed with one sample in every 5, 10 or 20 s reading 2.8, 3.0, 5.0 or 7.8 °C low
- **THEN** the finding holds within 11 s of the trip in every case, as without those samples

#### Scenario: A ramp with samples that read low
- **WHEN** the boiler rises by 1.2 °C a second with nothing commanded and one sample in every 5 s reads 10 °C low
- **THEN** the finding holds within 20 s

#### Scenario: Steps with the sensor's flicker
- **WHEN** every sample is up to 0.5 °C above or below its level and the reading steps up twice, by 2 to 6 °C each, from 5 to 40 s apart
- **THEN** there is no finding

#### Scenario: A low sample at the lag
- **WHEN** the boiler is at rest and the second at the lag holds one sample that reads 5 °C low
- **THEN** nothing is taken off the rise

### Requirement: The count of seconds at rest starts again when nothing connects it to now
The count SHALL be set to 0 when the alarm is raised, and when a judged second comes 90 s or more after the judged second before it. After 90 s no reading from before is left in the 45 to 90 s the boiler is compared with, so a rise in between would not be seen.

#### Scenario: Raised with a full count
- **WHEN** the boiler was at rest for five minutes, no report arrived for 89 s, and the boiler then rises with nothing commanded
- **THEN** the alarm that is raised cannot be acknowledged

#### Scenario: A silence of 88 s in which the boiler rose
- **WHEN** the count stands at 112, no report arrives for 88 s in which the boiler gains 30 °C, and it is then at rest
- **THEN** the alarm can be acknowledged about 165 s after the reports return, not 53 s

#### Scenario: A silence of a minute
- **WHEN** the count stands at 100, no report arrives for 60 s, and the boiler is as it was
- **THEN** the count goes on from 100

### Requirement: An acknowledgement without a check is told apart
When an acknowledgement is accepted because the boiler cannot be checked, the display SHALL log that it was unchecked, and the `alarm` column of the flight record (spec `flight-recorder`) SHALL read 2 from then until the alarm is raised again or the display restarts. An acknowledgement with the boiler shown at rest is logged as checked and leaves `alarm` 0.

#### Scenario: Unchecked
- **WHEN** the alarm is acknowledged after 120 s without a temperature sample
- **THEN** the reports that follow carry `alarm` 2

#### Scenario: Checked
- **WHEN** the alarm is acknowledged with the boiler at rest for 120 s
- **THEN** the reports that follow carry `alarm` 0

#### Scenario: Raised again
- **WHEN** `alarm` is 2 and the alarm is raised
- **THEN** `alarm` is 1

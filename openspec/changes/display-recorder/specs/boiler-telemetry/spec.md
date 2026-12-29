## ADDED Requirements

### Requirement: The display publishes the diagnostics on the web socket
When the newest sensor report carried diagnostics, the display SHALL add an object `bd` to the fast `evt:status` frame on `/ws`. Its members are `rt` (latest unfiltered sample), `sp` (setpoint held), `on` (heater on-fraction, 0 to 1), `f` (fault bits), `tr` (trip reason) and `pk` (highest temperature since the trip), each with the meaning and zero value the controller gives it.

#### Scenario: Fork controller
- **WHEN** the controller reports raw sample 101.2 °C, setpoint 101 °C, on-fraction 0.25, faults 0, trip reason 0 and peak 0
- **THEN** the next fast frame has `bd` equal to `{"rt":101.2,"sp":101,"on":0.25,"f":0,"tr":0,"pk":0}`

### Requirement: Published diagnostics are the controller's own values
The temperatures in `bd` (`rt`, `sp`, `pk`) SHALL be in °C as the controller measured or holds them: the display's temperature offset is not subtracted. `ct` and `tt` in the same frame stay the displayed values.

#### Scenario: Offset of 8
- **WHEN** the display's offset is 8, the steam target is 130 °C and the controller reports a raw sample of 120 °C
- **THEN** `bd.sp` is 138, `bd.rt` is 120, and `tt` is 130

### Requirement: No diagnostics object without fresh diagnostics
The fast frame SHALL NOT contain `bd` when the newest sensor report carried no diagnostics, or when the newest diagnostics are more than two seconds old.

#### Scenario: Stock controller
- **WHEN** the controller's sensor reports carry no diagnostics
- **THEN** no frame contains `bd`

#### Scenario: Diagnostics stop
- **WHEN** diagnostics were being reported and no sensor report has arrived for more than two seconds
- **THEN** the next fast frame has no `bd`

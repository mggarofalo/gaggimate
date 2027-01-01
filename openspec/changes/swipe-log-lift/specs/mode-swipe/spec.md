## ADDED Requirements

### Requirement: The log line shows what the lift was judged from
The `Swipe` log line SHALL also give the drag's last step (pixels along each axis, and milliseconds) and, when the press follows another, the milliseconds from that one's lift to this one's landing. A line written at the lift SHALL also give the milliseconds from the last sample to the read that found the finger up.

#### Scenario: A flick judged at the lift
- **WHEN** a flick changes page at the lift
- **THEN** its line gives the last step and how long after it the finger was found up, from which the point it was judged at can be worked out

#### Scenario: A line written during the press
- **WHEN** a drag gets its direction while the finger is down
- **THEN** its line gives the last step and no time to a lift

#### Scenario: A press soon after a lift
- **WHEN** a press lands 45 ms after the last one lifted and travels more than a tap may
- **THEN** its line says it landed 45 ms after the last lift

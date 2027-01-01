## MODIFIED Requirements

### Requirement: A press that travelled is not a tap
A press during which the finger was at any moment more than 14 px from where it landed on the glass SHALL end without a click on any widget, whatever it crossed on the way, and SHALL NOT toggle a switch it slid along. A press that stayed within 14 px SHALL click as before. The limit is `TRAVEL_LIMIT_PX` in `src/display/core/TouchGuard.h`.

#### Scenario: A short drag on start
- **WHEN** the owner presses the start control on the water page, slides 30 px and lifts
- **THEN** nothing starts

#### Scenario: A swipe that changes nothing
- **WHEN** the water page is the left-hand end, and the owner swipes right beginning on the start control
- **THEN** the water page stays and nothing starts

#### Scenario: There and back
- **WHEN** the owner presses a control, slides 40 px away, slides back onto it and lifts
- **THEN** the control is not clicked

#### Scenario: A tap with a little movement
- **WHEN** the owner presses the start control, moves 8 px and lifts
- **THEN** it starts, as a tap does

#### Scenario: A drag that ends on a control
- **WHEN** the owner presses the brew page 70 px to the side of its start control, slides onto the control and lifts there
- **THEN** no shot starts

#### Scenario: A slide along a switch
- **WHEN** the owner presses the pairing panel's "Require pairing" switch, slides 40 px along it and lifts
- **THEN** the switch keeps its state, and a tap on it still changes it

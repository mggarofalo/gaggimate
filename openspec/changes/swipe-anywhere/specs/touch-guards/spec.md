## MODIFIED Requirements

### Requirement: A press that travelled is not a tap
A press during which the finger was at any moment more than 14 px from where it landed on the glass SHALL end without a click on any widget, whatever it crossed on the way. A press that stayed within 14 px SHALL click as before. The limit is `TRAVEL_LIMIT_PX` in `src/display/core/TouchGuard.h`.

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
- **WHEN** the owner presses bare screen 70 px to the side of the brew page's start control, slides onto the control and lifts there
- **THEN** no shot starts

## ADDED Requirements

### Requirement: A drag is not a hold
A press that left the 14 px tap circle before the long-press time SHALL NOT raise a long press on any widget, however long it lasts. A press that stayed in the circle for the long-press time is a hold: it SHALL raise the long press as before and SHALL NOT be taken as a swipe on a mode page.

#### Scenario: A slow drag that begins on start
- **WHEN** the owner presses the start control on the brew page and drags slowly for two seconds
- **THEN** the flush caution does not open

#### Scenario: A hold
- **WHEN** the owner holds the start control on the brew page for 0.7 s without moving
- **THEN** the flush caution opens, as `flush-from-confirm` specifies

#### Scenario: A hold, then a slide
- **WHEN** the owner rests a finger on bare screen on the brew page for 0.6 s and then slides 120 px left
- **THEN** the brew page stays

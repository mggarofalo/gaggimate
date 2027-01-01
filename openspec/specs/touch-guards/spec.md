# touch-guards Specification

## Purpose

Defines which touches on the display count as taps and when the controls that heat, pump, sleep or wake take them. Upstream clicks the widget a press began on wherever the finger lifts, and a control that appears under a finger takes the next tap at once. The fork ends a press that travelled without a click, raises no long press from a drag, and makes the commanding controls ignore taps while their screen settles. It follows each press in the touch driver's own samples. The two numbers and the press are in `src/display/core/TouchGuard.h`; `src/display/ui/default/TouchGuards.cpp` applies them.

## Requirements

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

### Requirement: Commanding controls wait for the screen to settle
For 0.7 s after a screen appears, and after the brew page's warning confirmation appears, a tap SHALL be ignored by the controls that heat, pump, sleep or wake: wake on the standby screen, start and the hold on start, the water and steam toggle, the grind toggle, every standby control, and "start anyway" on the confirmation. Other controls, and swipes, SHALL NOT be held back. The time is `SETTLE_MS` in `src/display/core/TouchGuard.h`.

#### Scenario: Wake then start
- **WHEN** the owner taps the standby screen where the brew page's start control will be, and taps again 0.3 s after the brew page appears
- **THEN** the display wakes and no shot starts

#### Scenario: After the pause
- **WHEN** the owner taps start 0.8 s after the brew page appears
- **THEN** the shot starts

#### Scenario: Standby then wake
- **WHEN** the owner taps standby and touches the screen again 0.3 s after the standby screen appears
- **THEN** the machine stays in standby

#### Scenario: Two quick swipes
- **WHEN** the owner swipes from water to brew and again 0.3 s later
- **THEN** the steam page is shown

### Requirement: A drag is not a hold
A press that left the 14 px tap circle before the long-press time SHALL NOT raise a long press on any widget, however long it lasts. A press that stayed in the circle for the long-press time is a hold: it SHALL raise the long press as before and SHALL NOT be taken as a swipe on a mode page.

#### Scenario: A slow drag that begins on start
- **WHEN** the owner presses the start control on the brew page and drags slowly for two seconds
- **THEN** the flush caution does not open

#### Scenario: A hold
- **WHEN** the owner holds the start control on the brew page for 0.7 s without moving
- **THEN** the flush caution opens, as `flush-from-confirm` specifies

#### Scenario: A hold, then a slide
- **WHEN** the owner rests a finger on the brew page for 0.6 s and then slides 120 px left
- **THEN** the brew page stays

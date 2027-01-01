## ADDED Requirements

### Requirement: A swipe is judged from where the finger landed
On a mode page a drag SHALL count as a swipe left or right when the finger is first 60 px from where it landed and is then at least twice as far sideways as up or down: wherever it landed, whatever it crossed, however slowly it went. The control it landed on SHALL NOT be clicked or held. Any other drag SHALL change no page. The rule is in `src/display/core/Swipe.h`.

#### Scenario: A short swipe across a control's edge
- **WHEN** the brew page is shown and the owner drags 70 px left from bare screen across the edge of a control
- **THEN** the steam page is shown

#### Scenario: A swipe that begins on a button
- **WHEN** the brew page is shown and the owner swipes left beginning on the standby button
- **THEN** the steam page is shown and the machine is not put in standby

#### Scenario: On the tick ring and on the title
- **WHEN** the owner swipes left beginning on the ring of dial ticks, or on the page's title
- **THEN** the page to the right is shown

#### Scenario: A slow drag
- **WHEN** the owner drags 120 px left over one and a half seconds
- **THEN** the page to the right is shown

#### Scenario: A pause on the way
- **WHEN** the owner drags 40 px left, rests for 0.3 s and drags 40 px further
- **THEN** the page to the right is shown

#### Scenario: A diagonal drag
- **WHEN** the owner drags 70 px left and 50 px down
- **THEN** the page stays

#### Scenario: A drag that stops short
- **WHEN** the owner drags 40 px left and lifts
- **THEN** the page stays

### Requirement: Swipe up and the other screens keep LVGL's gesture
A swipe up SHALL open the menu as upstream does, and left and right on the profile and status screens SHALL act as before, each found by LVGL's own gesture recognition. On a mode page LVGL's left and right gesture SHALL do nothing.

#### Scenario: Swipe up
- **WHEN** a mode page is shown and the owner swipes up
- **THEN** the menu is shown

#### Scenario: The status screen
- **WHEN** a shot runs with the shot view and the owner swipes left
- **THEN** the other shot view is shown and the shot runs on

### Requirement: Every drag is logged
The display SHALL write one line to its log, at info level with the tag `Swipe`, for every press that travelled more than a tap may: its displacement from the landing point, how long it lasted, how many samples it had, and what was made of it (the page it changed to, why a swipe was ignored, or why it was no swipe).

#### Scenario: A swipe that changes page
- **WHEN** a swipe left on the brew page shows the steam page
- **THEN** the log has one line for it that says left and that the page changed

#### Scenario: A swipe that is ignored
- **WHEN** water runs and the owner swipes left
- **THEN** the log has one line for it that says something runs

#### Scenario: No swipe
- **WHEN** the owner drags 40 px and lifts
- **THEN** the log has one line for it that says it was short

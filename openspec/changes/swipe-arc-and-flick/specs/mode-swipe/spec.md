## MODIFIED Requirements

### Requirement: A swipe is judged from where the finger landed
On a mode page a drag SHALL count as a swipe left or right when the finger is 60 px or more from where it landed and at least twice as far sideways as up or down: wherever it landed, whatever it crossed, however slowly it went. The control it landed on SHALL NOT be clicked or held. Any other drag SHALL change no page. The rule is in `src/display/core/Swipe.h`.

#### Scenario: A short swipe
- **WHEN** the brew page is shown and the owner drags 70 px left from anywhere on it
- **THEN** the steam page is shown

#### Scenario: A swipe that begins on a button
- **WHEN** the brew page is shown and the owner swipes left beginning on the standby button
- **THEN** the steam page is shown and the machine is not put in standby

#### Scenario: On the tick ring and on the title
- **WHEN** the owner swipes left beginning on the ring of dial ticks, or on the page's title
- **THEN** the page to the right is shown

#### Scenario: A slow drag
- **WHEN** the owner drags 120 px left over three seconds
- **THEN** the page to the right is shown

#### Scenario: A pause on the way
- **WHEN** the owner drags 40 px left, rests for 0.3 s and drags 40 px further
- **THEN** the page to the right is shown

#### Scenario: A diagonal drag
- **WHEN** the owner drags 70 px left and 50 px down and lifts
- **THEN** the page stays

#### Scenario: A drag that stops short
- **WHEN** the owner drags 40 px left, stops and lifts
- **THEN** the page stays

## ADDED Requirements

### Requirement: A slanting drag is judged until it has a direction
A drag that is 60 px out but neither twice as far sideways as upright nor the reverse SHALL be judged again on every sample until it has a direction or the finger lifts. A direction, once given, SHALL stand for the rest of the press.

#### Scenario: An arc
- **WHEN** the owner's thumb goes 62 px left and 33 px up from where it landed and then runs level to 150 px left
- **THEN** the page to the right is shown

#### Scenario: The direction stands
- **WHEN** a drag has been taken as a swipe left and the finger then moves far down before it lifts
- **THEN** the page changed once, to the right-hand page, and nothing else happens

### Requirement: A drag that lifts while moving is judged where it was heading
The touch screen is read at intervals and reports no point once the finger is up, so a finger that lifts while moving was last seen short of where it got to. A drag that lifts with no direction SHALL be judged once more at the lift, at the point it would have reached by the read that found it lifted had it kept the speed of its last step, and no further than one such step. The log line SHALL say that it was judged at the lift.

#### Scenario: A flick
- **WHEN** the owner flicks 100 px left in a tenth of a second and the finger lifts as it moves
- **THEN** the page to the right is shown

#### Scenario: A drag that stopped first
- **WHEN** the owner drags 40 px left, stops there and lifts
- **THEN** the page stays, and the log says it was short

#### Scenario: A tap that slipped
- **WHEN** a press travels 20 px in all before it lifts
- **THEN** no page changes

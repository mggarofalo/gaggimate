# mode-swipe Specification

## Purpose

Defines what a left or right swipe does on the touch screen's brew, steam, water and grind screens. Upstream changes mode only through the menu (swipe up, then tap an icon) and ignores left and right there. The fork treats those screens as pages side by side (grind, water, brew, steam), lets a swipe move to the neighbouring page among the modes the menu offers, stopping at the ends, through the same functions as the menu's icons, and ignores it while something runs. It tells a swipe from where the finger landed, not by LVGL's gesture, and logs every drag. The order and the reasons a swipe does nothing are in `src/display/core/ModeMenu.h`, what a drag is in `src/display/core/Swipe.h`; `src/display/ui/default/ModeSwipe.cpp` applies them.

## Requirements

### Requirement: A left or right swipe on a mode screen changes mode
The brew, steam, water and grind screens SHALL behave as pages side by side, from left to right: grind, water, brew, steam. On any of them a swipe left SHALL show the page to the right and a swipe right the page to the left. A swipe towards a side with no further page SHALL do nothing. The change SHALL be made by the same function as a tap on that mode's icon in the menu. The order is in `src/display/core/ModeMenu.h`.

#### Scenario: Swipe left from brew
- **WHEN** the brew screen is shown, nothing is running, and the owner swipes left
- **THEN** the steam screen is shown and the machine is in steam mode, as after a tap on Steam in the menu

#### Scenario: Swipe right from brew
- **WHEN** the brew screen is shown and the owner swipes right
- **THEN** the water screen is shown and the machine is in water mode

#### Scenario: Swipe right from steam
- **WHEN** the steam screen is shown and the owner swipes right
- **THEN** the brew screen is shown and the machine is in brew mode

#### Scenario: Wrapping
- **WHEN** the steam screen, the right-hand end, is shown and the owner swipes left
- **THEN** the steam screen stays and the machine stays in steam mode; the pages do not wrap round

#### Scenario: The left-hand end without a grinder
- **WHEN** Grind is not offered, the water screen is shown, and the owner swipes right
- **THEN** the water screen stays and the machine stays in water mode

### Requirement: The swipe offers the modes the menu offers
The pages a swipe moves between SHALL be the ones the menu shows an icon for: Grind only when the menu shows it, and Water not on a dual-boiler machine. On a screen whose mode is not among them, a swipe in either direction SHALL show the brew screen.

#### Scenario: No grinder configured
- **WHEN** "Alt Relay / SSR2 Function" is None, Smart Grind is off, and the owner swipes right from the water screen
- **THEN** the water screen stays; no swipe shows the grind screen

#### Scenario: Grinder configured
- **WHEN** the menu shows Grind and the owner swipes right from the water screen
- **THEN** the grind screen is shown; another swipe right does nothing, and a swipe left shows the water screen again

#### Scenario: Grind turned off while its screen is up
- **WHEN** the grind screen is shown, Grind is then turned off in the web UI, and the owner swipes left or right
- **THEN** the brew screen is shown

#### Scenario: Dual boiler
- **WHEN** the machine has two boilers and the owner swipes left from the brew screen
- **THEN** the steam screen is shown as after a tap on Steam in the menu; a swipe right from there shows the brew screen, and a swipe right from brew does nothing unless Grind is offered

### Requirement: A swipe does not interrupt
A left or right swipe SHALL do nothing while a brew, steam, water or grind process is active, and while the brew screen shows the confirmation of a warning or the flush caution. It SHALL NOT change mode on the standby, status, menu and info screens. A swipe up SHALL open the menu as before, and left and right on the profile screen SHALL change profile as before.

#### Scenario: Water running
- **WHEN** the water screen is shown, water is being dispensed, and the owner swipes left
- **THEN** the water keeps running and the water screen stays

#### Scenario: Standby
- **WHEN** the standby screen is shown and the owner swipes left
- **THEN** the standby screen stays and the machine stays in standby: a swipe is not a tap (`touch-guards`)

#### Scenario: Swipe up
- **WHEN** the steam screen is shown and the owner swipes up
- **THEN** the menu is shown

#### Scenario: Flush caution
- **WHEN** the flush caution is shown on the brew page and the owner swipes left
- **THEN** the caution stays and the machine stays in brew mode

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

### Requirement: Swipe up and the other screens keep LVGL's gesture
A swipe up SHALL open the menu as upstream does, and left and right on the profile and status screens SHALL act as before, each found by LVGL's own gesture recognition. On a mode page LVGL's left and right gesture SHALL do nothing.

#### Scenario: Swipe up
- **WHEN** a mode page is shown and the owner swipes up
- **THEN** the menu is shown

#### Scenario: The status screen
- **WHEN** a shot runs with the shot view and the owner swipes left
- **THEN** the other shot view is shown and the shot runs on

### Requirement: Every drag is logged
The display SHALL write one line to its log, at info level with the tag `Swipe`, for every press that travelled more than a tap may: its displacement from the landing point, how long it lasted, how many samples it had, the longest time between two of them, and what was made of it (the page it changed to, why a swipe was ignored, or why it was no swipe).

#### Scenario: A swipe that changes page
- **WHEN** a swipe left on the brew page shows the steam page
- **THEN** the log has one line for it that says left and that the page changed

#### Scenario: A swipe that is ignored
- **WHEN** water runs and the owner swipes left
- **THEN** the log has one line for it that says something runs

#### Scenario: No swipe
- **WHEN** the owner drags 40 px and lifts
- **THEN** the log has one line for it that says it was short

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

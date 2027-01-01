# shot-view Specification

## Purpose

Defines what the 480×480 display shows during a shot when the web UI's "Brew Status Display" is not the progress bar. Upstream shows a Cartesian chart inside three ring gauges; the fork's first replacement, a stopwatch dial, could not be read on the panel, and the owner chose this design from mock-ups. A shot is shown as a dial (an open ring with a time band, a pressure band and a flow band, and the numbers in the centre) or as a glance view (the time band and the numbers, larger), with a swipe between them; both show the boiler temperature in a colour for too low, in range and too hot, and the weight when a scale is connected. The shot is in `src/display/ui/default/RadialShotModel.h`, the temperature rule in `RadialShotTemperature.h`, the picture in `RadialShotPaint.h` and the LVGL part in `RadialShotView.cpp`.

## Requirements

### Requirement: The setting picks the view a shot opens on
The status display mode setting SHALL have three values: progress (the default), dial and glance. On a 480×480 display with a pressure sensor, a brew whose profile is not a utility profile SHALL open on the dial when the setting is dial and on the glance view when it is glance. In progress mode the status screen SHALL be as upstream draws it. The web UI SHALL offer the three values as "Progress Bar", "Shot Dial" and "Shot Glance".

#### Scenario: Dial
- **WHEN** a brew with a non-utility profile starts and the setting is dial
- **THEN** the status screen shows the dial

#### Scenario: Glance
- **WHEN** a brew with a non-utility profile starts and the setting is glance
- **THEN** the status screen shows the glance view

#### Scenario: Progress
- **WHEN** a brew starts and the setting is progress
- **THEN** the status screen shows upstream's progress view and nothing of the shot view

#### Scenario: The setting changes while the status screen is open
- **WHEN** the setting changes from dial to progress while the dial is shown
- **THEN** at the next render pass the dial is hidden and the progress view is shown

### Requirement: A swipe switches between the dial and the glance view
While a shot view is shown, a swipe left or right SHALL show the other view, with the whole shot drawn. The choice SHALL last until the next brew starts and SHALL NOT be saved. Two dots under the stop control SHALL mark which view is shown. A swipe up SHALL open the menu as it does today. A swipe SHALL NOT activate the stop control, wherever it starts.

#### Scenario: Swipe to the glance view
- **WHEN** the dial is shown 10 s into a shot and the person swipes left
- **THEN** the glance view is shown with the time band filled to 10 s, and the second dot is the bright one

#### Scenario: The next brew
- **WHEN** the setting is dial, the person swiped to the glance view during a shot, and the next brew starts
- **THEN** the status screen shows the dial

#### Scenario: A swipe that starts on the stop control
- **WHEN** a swipe left starts on the stop control during a shot
- **THEN** the view changes and the brew keeps running

### Requirement: The view shows only a brew it saw start
Once its buffer exists the view SHALL follow every brew, whatever the setting and the screen shown. It SHALL take a brew only if it first sees that brew within 3 s of its start, and SHALL show only a brew it took. For any other brew the status screen SHALL be as upstream draws it in chart mode.

#### Scenario: The setting changes twice during a shot
- **WHEN** the setting changes from dial to progress and back during a shot the view shows
- **THEN** the dial shows the whole shot, with the samples taken while it was hidden

#### Scenario: The setting is changed late
- **WHEN** a shot view is chosen for the first time 10 s into a brew
- **THEN** upstream's chart shows for that brew, with nothing hidden, and the shot view shows for the next brew

### Requirement: The view hides what it replaces, and only while it shows
While a shot view is shown, the status screen's ring gauges and its progress and chart contents SHALL be hidden, so they neither draw nor take touches. Whenever the view is not shown they SHALL be as upstream draws them: in progress mode, on a display of another size, and when the view cannot be built.

#### Scenario: A shot view is shown
- **WHEN** the dial or the glance view is shown
- **THEN** the Cartesian chart, its legend, its pause button and the ring gauges are not drawn and take no touches

#### Scenario: Another display size
- **WHEN** the display is not 480×480
- **THEN** the status screen is as upstream draws it and the view allocates nothing

### Requirement: The ring is open and spans the profile's time
Both views SHALL draw time on an open ring of 300° that starts at 7 o'clock and runs clockwise to 5 o'clock. The ring SHALL span the profile's total duration, and at least 10 s. When a shot runs more than 1 s past the span, the span SHALL become the next multiple of 10 s that holds the shot. A line across the bands (the hand) SHALL mark the present while the shot runs. Past 600 s the picture SHALL stop and the numbers SHALL continue.

#### Scenario: A 28 s profile at 14 s
- **WHEN** a shot on a profile of 28 s has run 14 s
- **THEN** the hand is at 12 o'clock, halfway along the ring

#### Scenario: The shot outruns its profile
- **WHEN** a shot on a profile of 28 s has run 29.5 s
- **THEN** the ring spans 30 s

#### Scenario: The shot ends early
- **WHEN** a shot on a profile of 40 s ends at 27 s
- **THEN** the picture stops at 27 s of 40 and the rest of the ring is empty

### Requirement: The time band shows time used, time planned and the phases
The outermost band SHALL be bright where time has passed, mid grey where the plan still allows time, and faint beyond the plan. It SHALL have a gap at every 10 s. Every second phase SHALL be a shade darker. While the brew stops on weight and a scale is connected, the time still allowed SHALL be dimmer than a plan by time. When the shot has finished the planned part SHALL be removed.

#### Scenario: Gaps
- **WHEN** the ring spans 28 s
- **THEN** the time band has gaps at 10 s and 20 s and none at its ends

#### Scenario: Finished
- **WHEN** a shot on a profile of 40 s ends at 27 s
- **THEN** the time band is bright to 27 s and faint from there to the end

### Requirement: Pressure and pump flow are two bands on one value scale
The dial SHALL draw pressure in the band inside the time band and pump flow in the band inside that. Each SHALL be filled from its zero line to the reading, with a brighter edge along the reading, in the theme's pressure and flow colours. A reading of zero SHALL keep its edge. Both bands SHALL use the same full-scale value, written with its unit where each band starts. The glance view SHALL draw neither band.

#### Scenario: Half scale
- **WHEN** the scale's top is 12 and the pressure is 6 bar
- **THEN** the pressure band is filled to half its height

#### Scenario: No pressure
- **WHEN** a water-only shot reads 0 bar for 20 s
- **THEN** the pressure band shows its edge along the zero line for those 20 s

### Requirement: The value scale starts from the plan and only grows
The scale's top SHALL be one of 4, 8, 12 and 16. A shot SHALL start at the smallest that holds the profile's highest controlled target plus 10 %. When a pressure or flow reading exceeds the top, the top SHALL become the smallest step that holds the reading. It SHALL never shrink during a shot. For 2 s after it grows the top line SHALL read "Scale now 0-N" and the scale labels SHALL be in the text colour, and the bands SHALL be redrawn to the new scale as a wipe from the ring's start over 0.75 s.

#### Scenario: A 9 bar profile
- **WHEN** a shot starts on a profile whose highest target is 9 bar
- **THEN** the scale's top is 12

#### Scenario: A reading passes the top
- **WHEN** the top is 4 and the pressure reads 6.8 bar
- **THEN** the top becomes 8, the top line reads "Scale now 0-8" for 2 s, and 2 bar is drawn at a quarter of the band from then on

#### Scenario: A reading above every step
- **WHEN** a flow reading is 17 ml/s
- **THEN** the top is 16 and the band is full

### Requirement: Targets are dashes at their value
Behind the hand the dial SHALL draw the target the controller applied at each moment as dashes in the band of the quantity the phase controls, wherever the reading missed it by more than 3 px. Ahead of the hand it SHALL draw each planned phase's target as dashes, with later phases starting where the current phase is planned to end, or now if that has passed. A thin line across both bands SHALL mark where each phase starts. When the shot has finished nothing SHALL be drawn ahead of it.

#### Scenario: No pressure against a 9 bar target
- **WHEN** a phase asks for 9 bar and the pressure reads 0 bar
- **THEN** the dashes run at 9 bar above the edge at zero

#### Scenario: On target
- **WHEN** a phase asks for 9 bar and the pressure reads 9.0 bar
- **THEN** no dashes are drawn over that part of the trace

#### Scenario: A phase ends early
- **WHEN** a phase planned for 10 s ends at 7 s
- **THEN** the next phase's dashes and its line start at 7 s

### Requirement: The centre shows the numbers with their units
Both views SHALL show, in the centre: the largest number, which is the weight in grams when a scale is connected and otherwise the seconds run; under it the target ("of 28 s", "of 36 g") when there is one; and pressure and pump flow in their colours, captioned "of 9 bar" or "of 2.5 ml/s" for the quantity the phase controls and "bar" or "ml/s" otherwise. With a scale connected the seconds SHALL join pressure and flow. The glance view SHALL show the same numbers larger.

#### Scenario: No scale, 20 s into a 28 s profile at 9 bar
- **WHEN** the shot has run 20.4 s
- **THEN** the centre reads "20" with "s", "of 28 s", the pressure captioned "of 9 bar" and the flow captioned "ml/s"

#### Scenario: A scale, 21.6 g of 36 g
- **WHEN** a scale is connected and reads 21.6 g on a profile that stops at 36 g
- **THEN** the centre reads "21.6" with "g", "of 36 g", and a row of seconds, pressure and flow

### Requirement: Weight shows only with a scale connected
The weight number SHALL show only while the brew's weight comes from a Bluetooth or hardware scale. A weight estimated from pump flow SHALL never show. When such a brew stops on weight, a coffee colour SHALL rise in the centre in proportion to the weight and be full at the profile's target weight. A scale with no weight target SHALL show the number and no fill. After the pump stops the weight SHALL keep following the scale for as long as the firmware measures the shot.

#### Scenario: Half the target
- **WHEN** the scale reads 18 g and the target weight is 36 g
- **THEN** the lower half of the centre is filled

#### Scenario: No scale
- **WHEN** no scale is connected
- **THEN** the centre has no fill and no weight number

#### Scenario: A scale and a profile by time
- **WHEN** a scale is connected and the profile has no weight target
- **THEN** the weight number shows and the centre has no fill

### Requirement: Temperature is a number in one of three colours
Both views SHALL show the boiler temperature as a whole number of degrees, cut down as the other screens cut it. It SHALL be green when that number is within max(2 °C, 2 % of the target) of the temperature target in force, yellow when it is lower and red when it is higher. That margin SHALL be the one the "Temperature not stable" warning uses, defined once. A new colour SHALL show only after it has held for four samples (1 s). No temperature SHALL show until a reading above zero has arrived.

#### Scenario: In range
- **WHEN** the target is 93 °C and the boiler reads 91.2 °C
- **THEN** the number is "91" and green

#### Scenario: Too low
- **WHEN** the target is 93 °C and the boiler has read under 91 °C for 1 s
- **THEN** the number is yellow

#### Scenario: Too hot
- **WHEN** the target is 93 °C and the boiler has read 96 °C or more for 1 s
- **THEN** the number is red

#### Scenario: A blip
- **WHEN** one sample reads 90 °C between samples that read 91 °C, with a target of 93 °C
- **THEN** the number stays green

### Requirement: A change of temperature target is given time
When the temperature target in force changes during a shot, the colour SHALL stay as it was, and readings SHALL NOT count towards the lowest and highest of the shot, until the reading is in range of the new target or 2 s per degree of the change have passed, whichever is first, and never for more than 30 s. After that the colour rule SHALL apply against the new target.

#### Scenario: A phase asks for 3 °C more
- **WHEN** the target rises from 90 to 93 °C while the boiler reads 90 °C and the number is green
- **THEN** the number stays green for 6 s, and turns yellow a second later if the boiler still reads under 91 °C

#### Scenario: The boiler arrives early
- **WHEN** the boiler reads 91 °C 2 s after that change
- **THEN** the wait ends and the number is green by the rule

### Requirement: A pressure shortfall is said in words
While a shot runs, the top line of the centre SHALL read "No pressure" when the phase has asked for 2 bar or more for 8 s and the pressure is under 1 bar, and "Low pressure" when it is under half the target. Both SHALL be in the warning colour. Otherwise the top line SHALL be empty, except for the scale change.

#### Scenario: Water only
- **WHEN** a phase has asked for 9 bar for 8 s and the pressure reads 0.1 bar
- **THEN** the top line reads "No pressure"

#### Scenario: The first seconds
- **WHEN** a phase has asked for 9 bar for 5 s and the pressure reads 0.3 bar
- **THEN** the top line is empty

### Requirement: A finished shot keeps its picture and shows its result
When the brew ends, the picture SHALL stay, without the hand and the plan ahead. The numbers SHALL become the shot's time in tenths of a second, its peak pressure ("peak bar"), its average pump flow while the pressure was above 1 bar ("avg ml/s") and its lowest temperature in that reading's colour, or the highest when the boiler ran too hot and strayed further that way. With a scale the weight SHALL stay the largest number, over the time and, when the profile has a dose, the ratio.

#### Scenario: No scale
- **WHEN** a shot ends at 28.07 s with a peak of 9.2 bar and a lowest temperature of 80 °C against 93 °C
- **THEN** the centre reads "28.1" with "s", "9.2" over "peak bar", and "80" with "°C lowest" in yellow

#### Scenario: With a scale
- **WHEN** a shot with an 18 g dose ends at 27.3 s with 36.6 g in the cup
- **THEN** the centre reads "36.6" with "g" over "in 27.3 s • 1 : 2.0"

### Requirement: The finished screen says how the shot ended
The top line of a finished shot SHALL read "Target reached" when the brew ended on its weight or ratio target, "Stopped" when it was stopped before the profile finished, "Safety stop" when the firmware's safety time ended it, and "Finished" otherwise. When the profile asked for 2 bar or more, the shot ran more than 8 s and the pressure never reached 1 bar, it SHALL instead read "No pressure built" in the warning colour.

#### Scenario: Weight target
- **WHEN** the brew's last phase ends on its weight target
- **THEN** the top line reads "Target reached"

#### Scenario: Stopped by hand
- **WHEN** the person stops a brew 12 s into a 28 s profile
- **THEN** the top line reads "Stopped"

#### Scenario: Water only
- **WHEN** a 28 s shot against a 9 bar target peaks at 0.1 bar
- **THEN** the top line reads "No pressure built"

### Requirement: One stop control does what the status screen's buttons do
Both views SHALL show one control in the ring's gap: a square on a disc while the brew runs, and the check when it has ended. Touching it SHALL do what the status screen's pause and check buttons do: stop a running brew, and leave the status screen after a finished one.

#### Scenario: Stop
- **WHEN** the person touches the control during a shot
- **THEN** the brew stops and the control becomes the check

#### Scenario: Leave
- **WHEN** the person touches the check of a finished shot
- **THEN** the display leaves the status screen as it does from upstream's check

### Requirement: An error replaces the view
The view SHALL be a part of the status screen, so that whatever replaces the status screen replaces the view: a controller error, an update, a lost controller. It SHALL NOT be drawn on a layer above the screens.

#### Scenario: Error 4 during a shot
- **WHEN** the controller reports error 4 while a shot view is shown
- **THEN** the standby screen with the error is shown and nothing of the view is on it

### Requirement: The view's cost is bounded
The view SHALL allocate its memory once, the first time it is to show, and keep it. If that fails it SHALL never show and upstream's chart SHALL. A render pass SHALL allocate nothing, SHALL paint only the slots of the ring whose content changed and the rows of the centre the weight fill moved through, and SHALL paint and log nothing while it holds the process lock. Labels SHALL be written only when their text changes.

#### Scenario: One new sample
- **WHEN** a sample arrives 10 s into a shot that neither rescales nor changes phase
- **THEN** only the slots between the old hand and the new hand are painted

#### Scenario: No memory
- **WHEN** the allocation fails
- **THEN** the status screen is as upstream draws it in chart mode, for this and every later brew

### Requirement: Painting what changed equals painting everything
After every render pass the picture SHALL be, pixel for pixel, what painting the whole view from the shot's samples at that moment would give, in both views and across a rescale, a longer ring, a phase change, a change of view and the end of the shot.

#### Scenario: A scripted shot
- **WHEN** a scripted shot with a rescale, a late phase change and an overrun is painted pass by pass
- **THEN** after every pass the buffer equals a full repaint

### Requirement: The view follows the theme
The view SHALL take its background, text, pressure and flow colours from the selected theme and SHALL repaint when the theme changes.

#### Scenario: Light theme
- **WHEN** the theme changes to light while a finished shot is shown
- **THEN** the picture is repainted on the light background with the light theme's colours

### Requirement: The stack monitor reports the UI task
The stack monitor's line on the serial log SHALL include the least free stack of the task the view runs on, as `DefaultUI::loop <bytes>`.

#### Scenario: The line
- **WHEN** the stack monitor logs
- **THEN** the line ends with `DefaultUI::loop <n>`, or -1 when there is no such task

### Requirement: A bench build can show a shot without coffee
A build with `GM_SHOT_VIEW_DEMO` defined SHALL draw a scripted pressure and flow that follow the applied targets in place of the measured ones, and SHALL log once when a shot ends how many repaints it took and how long the slowest was. Nothing else SHALL change. Builds without the flag SHALL contain none of this.

#### Scenario: A bench brew
- **WHEN** a brew runs on a bench build with no water in the machine
- **THEN** the dial shows pressure and flow following the profile's targets, and the log has one line with the repaint times when it ends

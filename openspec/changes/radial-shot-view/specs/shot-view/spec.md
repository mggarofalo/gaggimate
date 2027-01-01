## ADDED Requirements

### Requirement: Chart mode shows the radial shot view on a 480×480 display
While the status screen is shown in chart mode, a display of 480×480 pixels SHALL show the radial shot view in place of the Cartesian shot chart. Chart mode is the condition under which upstream shows that chart: the status display mode setting is "chart", the machine reports a pressure sensor, and the brew's profile is not a utility profile. The decision SHALL be made anew on every pass of the UI's render loop from the current state.

#### Scenario: Chart mode
- **WHEN** a brew with a non-utility profile starts on a 480×480 display with a pressure sensor and the status display mode is "chart"
- **THEN** the status screen shows the radial shot view

#### Scenario: The mode changes while the status screen is open
- **WHEN** the status display mode changes from "chart" to "progress" while the radial view is shown
- **THEN** at the next render pass the radial view is hidden and the progress view is shown

### Requirement: The view shows only a brew it saw start
Once its buffer exists the view SHALL follow every brew, whatever the status display mode and the screen shown. It SHALL take a brew only if it first sees that brew within 3 s of its start, and SHALL show only a brew it took. For any other brew the status screen SHALL be as upstream draws it.

#### Scenario: The mode changes twice during a shot
- **WHEN** the status display mode changes from "chart" to "progress" and back during a shot the view shows
- **THEN** the dial shows the whole shot, with the samples taken while it was hidden

#### Scenario: Chart mode is chosen late
- **WHEN** chart mode is chosen for the first time 10 s into a brew
- **THEN** upstream's chart shows for that brew, with nothing hidden, and the radial view shows for the next brew

### Requirement: The view hides what it replaces, and only while it shows
While the radial view is shown, the status screen's ring gauges and its progress and chart contents SHALL be hidden, so they neither draw nor take touches. Whenever the view is not shown they SHALL be as upstream draws them: in progress mode, on a display of another size, and when the view cannot be built.

#### Scenario: Chart mode
- **WHEN** the radial view is shown
- **THEN** the Cartesian chart, its legend, its pause button and the ring gauges are not drawn and take no touches

#### Scenario: Progress mode
- **WHEN** the status display mode is "progress"
- **THEN** the status screen shows the progress view and the ring gauges exactly as before

#### Scenario: The view cannot be built
- **WHEN** the view's pixel buffer cannot be allocated, or an object of the generated status screen that the view hides is missing
- **THEN** nothing is hidden and the status screen is as upstream draws it

### Requirement: Time is the angle on a 60 s or 120 s dial
The view SHALL map elapsed shot time to an angle clockwise from 12 o'clock, `angle = 360° × elapsed / period`. The period SHALL be 60 s while the profile's planned total duration and the elapsed time are both at most 60 s, and 120 s otherwise. It SHALL NOT return to 60 s during a shot. Past 120 s nothing more SHALL be drawn on the dial, and the timer SHALL keep counting.

#### Scenario: An ordinary shot
- **WHEN** a profile planned at 28 s has run for 28 s
- **THEN** the drawn part of the dial ends at 168°, just short of 6 o'clock

#### Scenario: A long profile
- **WHEN** a profile planned at 95 s starts
- **THEN** the dial is the 120 s dial from the start, and at 95 s the drawn part ends at 285°

#### Scenario: A shot that overruns
- **WHEN** a profile planned at 28 s is still running at 60 s
- **THEN** the dial becomes the 120 s dial once, what was drawn now covers the first half of the circle, and the shot continues from 6 o'clock

### Requirement: Samples are placed by elapsed time
The view SHALL record one sample per 250 ms of shot time and SHALL keep 120 s of samples. A sample's place SHALL come from the elapsed time, not from the number of samples taken. A sample that a late render pass skipped SHALL take the reading of the pass that follows it. Past 120 s nothing more SHALL be drawn, and the peak pressure and the average flow SHALL still cover the whole shot.

#### Scenario: A late render pass
- **WHEN** no render pass runs for 700 ms during a shot
- **THEN** the samples of that gap are filled with the next reading, and the drawn part of the dial still ends at the angle of the elapsed time

#### Scenario: A shot longer than the dial
- **WHEN** a shot runs 125 s and its highest pressure comes after 120 s
- **THEN** the dial is full and unchanged after 120 s, and the finished view's "peak" is that pressure

### Requirement: Flow and pressure are two rings on fixed scales
The view SHALL draw pump flow as a solid fill from radius 92 outward at 6 pixels per ml/s, held to the range 0 to 6 ml/s, and pressure as a solid fill from radius 134 outward at 6 pixels per bar, held to the range 0 to 12 bar, each for the angle of its sample. The scales SHALL NOT change with the data.

#### Scenario: Nine bar
- **WHEN** a sample's pressure is 9.0 bar and its pump flow is 2.0 ml/s
- **THEN** at that sample's angle the pressure ring is filled from radius 134 to 188 and the flow ring from radius 92 to 104

#### Scenario: Values beyond the scale
- **WHEN** a sample's pressure is 14 bar and its pump flow is 9 ml/s
- **THEN** the pressure ring is filled to radius 206 and the flow ring to radius 128, and nothing is drawn beyond them

### Requirement: The applied target is a dim track under the shot
For the quantity the current phase controls (pressure or flow), each sample SHALL keep the target applied when it was taken. Behind the head the view SHALL draw that ring from its inner radius to the target's radius in a dimmed shade of the ring's colour wherever the measured fill does not cover it. A phase that drives the pump by a percentage, and a target of zero, SHALL have no track.

#### Scenario: On target
- **WHEN** a phase targets 9 bar and the measured pressure is 9 bar
- **THEN** behind the head the pressure ring is solid to radius 188 and no dim track shows

#### Scenario: Short of target
- **WHEN** a phase targets 9 bar and the measured pressure is 5 bar
- **THEN** behind the head the ring is solid from radius 134 to 164 and dim from 164 to 188

#### Scenario: A simple profile
- **WHEN** the profile drives the pump at 100 % with no pressure or flow target
- **THEN** both rings show only the measured fills

### Requirement: The plan is drawn ahead of the head
While the shot runs, the view SHALL draw the same dim track ahead of the head for the current phase and each later phase: flat at the phase's configured target over its maximum duration, with later phases placed after the current phase's actual start plus the maximum durations between. When the phase changes, the part ahead SHALL be redrawn from the new phase's actual start. A later phase whose target is taken from the measurement at its start SHALL have no track.

#### Scenario: The plan ahead
- **WHEN** a 20 s phase at 9 bar has run for 5 s and a 12 s phase at 6 bar follows
- **THEN** ahead of the head the pressure ring is dim to radius 188 up to the angle of 20 s and dim to radius 170 from there to the angle of 32 s

#### Scenario: A phase ends early
- **WHEN** a pre-infusion phase with a maximum of 10 s ends after 6 s on a pressure target
- **THEN** the next phase's track starts at the angle of 6 s, and the phases after it move 4 s earlier

### Requirement: A finished shot shows only what happened
When the shot ends, the view SHALL clear everything it drew as planned ahead of the head, in both rings and on the rim, and SHALL keep the rest of the dial as it was.

#### Scenario: The shot ends before the plan does
- **WHEN** a shot planned at 40 s stops at 31 s on its weight target
- **THEN** nothing is drawn as planned beyond the angle of 31 s

### Requirement: The rim shows elapsed and planned time and the phases
Between radius 214 and 222 the view SHALL draw a track: the text colour for the elapsed part, a mid grey from the head to the profile's planned end while the shot runs, a faint grey elsewhere, with a gap at every multiple of 5 s. Between radius 224 and 234 it SHALL draw a pip in the text colour at the angle where each phase began and, while the shot runs, a mid grey pip where each later phase is planned to begin. A planned pip SHALL go when the head passes it.

#### Scenario: Reading the time
- **WHEN** a shot on the 60 s dial has run 30 s
- **THEN** the bright part of the rim track ends at 6 o'clock and has six gaps

#### Scenario: A phase overruns
- **WHEN** a phase planned to end at 10 s ends at 14 s
- **THEN** there is a pip at the angle of 14 s and none at the angle of 10 s

#### Scenario: Two dials
- **WHEN** the dial is the 120 s dial
- **THEN** the rim track has 24 gaps around the circle instead of 12

### Requirement: The centre shows the numbers
Inside radius 88 the view SHALL show the pressure in bar and the pump flow in ml/s, each to one decimal place, and the shot timer as minutes and seconds. When the shot has ended they SHALL show the peak pressure, the average pump flow and the final time, with the captions "peak" and "avg".

#### Scenario: Running
- **WHEN** a shot has run 24 s at 9.0 bar and 2.1 ml/s
- **THEN** the centre reads "9.0" over "bar", "2.1" over "ml/s" and "0:24"

#### Scenario: Finished
- **WHEN** a shot ends by itself after 31 s with a peak of 9.2 bar and an average flow of 2.4 ml/s
- **THEN** the view stays, the dial is frozen, and the centre reads "9.2" over "peak", "2.4" over "avg" and "0:31"

### Requirement: The view has one stop control
The view SHALL show one control: the status screen's pause image while the brew is active and its check image otherwise. A tap on it SHALL do what the status screen's pause and check buttons do (stop the brew and clear it). Nothing else in the view SHALL take touches.

#### Scenario: Stopping a shot
- **WHEN** the pause control is tapped while a shot runs
- **THEN** the shot stops and the display returns to the brew screen, as from the status screen's pause button

#### Scenario: Leaving a finished shot
- **WHEN** the check control is tapped after a shot has ended
- **THEN** the display returns to the brew screen

### Requirement: An error or another screen replaces the view
The view SHALL be part of the status screen and SHALL NOT be drawn on LVGL's top or system layer, so that whenever the display shows another screen (the standby screen for an error, an update or a lost controller; the brew screen; the menu) the view is not on the display.

#### Scenario: Thermal error during a shot
- **WHEN** the controller reports error 4 while the radial view is shown
- **THEN** the shot stops and the standby screen with the error text is shown, with nothing of the radial view on it

### Requirement: The view follows the theme
The view SHALL take its colours from the current theme: the background, the text colour, the pressure colour and, for flow, the progress colour, except on the light theme, where flow is `#0a8f5e`. The plan track SHALL be 25 % of the ring's colour over the background. When the theme changes the whole view SHALL be redrawn in the new colours.

#### Scenario: Light theme
- **WHEN** the theme is changed to light while a finished shot is shown
- **THEN** the same dial is drawn on the light background with the light theme's colours

### Requirement: The view allocates once
The view SHALL allocate its pixel buffer (480×480 pixels of 16 bits) and its samples once, in PSRAM, the first time it is shown, and SHALL keep them. It SHALL NOT allocate for a sensor report, a sample, a frame or a number that changes: the number labels SHALL show text held in the view's own buffers.

#### Scenario: A sample arrives
- **WHEN** one more sample is recorded during a shot and the pressure shown changes from "8.9" to "9.0"
- **THEN** no memory is allocated

#### Scenario: The status screen is created again
- **WHEN** the status screen is deleted and created again while a finished shot is kept
- **THEN** the same dial is shown again from the kept buffer, without allocating

### Requirement: The view's redraw is bounded
The view SHALL draw by writing pixels into its buffer in the UI task's render pass, never from an LVGL draw callback. It SHALL write only the pixels of the slots that changed, and SHALL ask LVGL to redraw the bounding boxes of those slots between radius 91 and 234, taken one quadrant at a time, and the number labels whose text changed. Every slot changes only when a shot starts, when the period changes and when the theme changes.

#### Scenario: A sample arrives
- **WHEN** one more sample is recorded during a shot, with no phase change
- **THEN** the area LVGL is asked to redraw for the dial is one box of at most 12,000 pixels, no longer than 150 pixels in either direction

#### Scenario: A phase change
- **WHEN** a profile planned to end at 28 s moves to its next phase 6 s into a shot
- **THEN** only the pixels between the angles of 6 s and 28 s are written, and LVGL is asked to redraw two boxes, one in each quadrant those angles are in

#### Scenario: The end of a shot
- **WHEN** a shot planned to end at 40 s stops at 31 s
- **THEN** only the pixels between the angles of 31 s and 40 s are written

### Requirement: The view does not paint or log under the process lock
The view SHALL hold the controller's process lock only while it copies what it needs of the brew, and SHALL NOT paint, call LVGL or log while it holds the lock. A build without `GM_SHOT_VIEW_DEMO` SHALL NOT log for a sample, a phase change, a repaint or the end of a shot.

#### Scenario: A phase change needs a repaint
- **WHEN** the view repaints the plan after a phase change
- **THEN** the process lock is free during the repaint, so the controller's logic and the scale's callback do not wait for it

### Requirement: The stack monitor reports the UI task
The line the display writes to its serial log once a minute with the least free stack of named tasks SHALL include the UI task (`DefaultUI::loop`), which runs the view's drawing.

#### Scenario: On the bench
- **WHEN** the display has run for a minute
- **THEN** the serial log has a line `Stack min free: …, DefaultUI::loop <n>` with the bytes of stack that task has never used

### Requirement: A bench build can show a scripted shot
A display built with `GM_SHOT_VIEW_DEMO` defined SHALL, for the radial view only, use a scripted pressure and flow that follow the applied targets in place of the measured ones. Such a build SHALL also log, once when a shot ends, how many repaints the shot took, their total time and the slowest. A build without the flag SHALL NOT contain this behaviour.

#### Scenario: Bench
- **WHEN** a display built with the flag runs a brew with the controller on a bench that cannot build pressure
- **THEN** the radial view shows both rings filling as for a real shot

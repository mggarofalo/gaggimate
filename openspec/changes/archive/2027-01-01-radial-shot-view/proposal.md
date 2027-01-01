## Why

The round display shows a running shot either as a progress bar or, in the "chart" status display mode upstream added, as a small Cartesian line chart with a rolling 30 s window. Neither uses the shape of the panel, and neither answers from a metre away what the person pulling the shot wants to know: is the shot doing what the profile planned.

The first build of this change drew one stopwatch dial. The owner saw it on the panel and could not read it ("Not clear now to read it. UI needs improvement."). Two designers and a synthesis then produced mock-ups, and the owner chose from them: "two bands is preferable. glance view is nice and should be an option. I like Designer A for the weight (rising color in the center). temperature is another piece of data worth showing in the shot view." This change is rewritten to that design; the stopwatch dial is gone.

## What Changes

- On a 480×480 display the status screen can show a shot in two new views, in place of upstream's Cartesian chart and ring gauges:
  - **The dial.** An open ring that starts at 7 o'clock and runs clockwise to 5 o'clock, with three bands, outside in: time, pressure, pump flow. The centre holds the numbers.
  - **The glance view.** The time band alone, wider, and the same numbers larger, to read from across the room.
- The ring spans the profile's total time, cut into a segment per 10 s. A shot that ends early stops short; one that runs over adds 10 s at a time.
- Pressure and flow share one value scale (4, 8, 12 or 16) that starts from the profile's highest target and grows during the shot when a reading passes its top.
- The target is a row of dashes at its real value: the target the controller applied behind the hand, the planned phases ahead of it.
- With a scale connected, the weight is the large number and a coffee colour rises in the centre, full at the profile's target weight. Without a scale neither shows.
- The boiler temperature is a number coloured yellow (too low), green (in range) or red (too hot), by the margin the "Temperature not stable" warning already uses.
- A swipe left or right switches between the two views for the shot on screen. The web UI's "Brew Status Display" setting picks what a shot opens on: Progress Bar (the default, unchanged), Shot Dial or Shot Glance.
- A finished shot keeps its picture and shows the time, peak pressure, average flow, the lowest temperature, the weight with its ratio, and a word for how it ended.
- The stack monitor's line on the serial log also reports the UI task.
- A build flag for the bench, off by default, replaces the measured pressure and flow with a scripted curve so the view can be seen on a machine that cannot pull a shot.

Runs on the display and its web UI only. `PROTOCOL_VERSION` does not change. No controller or bridge code changes.

Out of scope:

- A temperature chart, phase and profile names, puck flow, puck resistance, water pumped, and weight estimated from flow.
- Swiping to or from the progress bar screen, and any change to that screen.
- Displays that are not 480×480: they keep upstream's chart.
- Anti-aliasing of the picture.

Upstream candidate: possibly, as an alternative chart for round panels. Not sent from here.

## Capabilities

### New Capabilities
- `shot-view`: what the display's status screen shows for a running and a finished shot outside progress mode: the dial and the glance view, what their bands, numbers and colours mean, how the views are chosen and switched, when they show, and what they hold and cost.

### Modified Capabilities

None. The flight recorder, boiler telemetry and the error path are untouched; `shot-view` states that an error replaces the view as it replaces the status screen today.

## Impact

- New: `src/display/ui/default/RadialShotModel.h` (the shot, its scales and its numbers), `RadialShotPaint.h` (the rasteriser), `RadialShotTemperature.h` (the colour rule), none with LVGL or Arduino types; `RadialShotView.{h,cpp}` (the LVGL part); `radial_shot_digits_64.c` and `radial_shot_digits_96.c` (digits of Montserrat Medium at 64 and 96 px); `src/display/core/TemperatureMargin.h` (the margin the warning and the view share); `test/test_radial_shot/`; `scripts/shot_view_simtest.py`.
- Edited upstream files: `src/display/ui/default/DefaultUI.cpp` (one include, one call, one condition), `src/display/core/Settings.h` (one enum value), `src/display/core/WarningManager.cpp` (the margin by name), `web/src/pages/Settings/tabs/GeneralTab.jsx` and the eight `web/src/locales/*/messages.po` (the setting's three options), `platformio.ini` (the native suite's line in the comment). See design.
- Edited fork files: `src/display/plugins/StackMonitorPlugin.cpp`, the simulator (`sim/`), `FORK.md`.
- Memory: one 460,800-byte picture in PSRAM with about 35 KB of samples and slot descriptions beside it, allocated once the first time a view shows and kept. About 26 KB of flash for the two digit fonts.

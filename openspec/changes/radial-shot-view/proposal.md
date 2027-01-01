## Why

The round display shows a running shot either as a progress bar or, in the "chart" status display mode upstream added, as a small Cartesian line chart with a rolling 30 s window. Neither uses the shape of the panel, and neither answers from a metre away the one thing the person pulling the shot wants to know: is the shot doing what the profile planned.

The first review of this fork proposed: "Radial shot view on the round panel. Time as angle, pressure and flow as radius, target as a ghost arc. Display-only. Build it in the simulator." The owner asked for it to be built ("send an agent to build the live-shot activity screen"), narrow and bulletproof.

## What Changes

- In the chart status display mode, on a 480×480 display, the status screen shows a **radial shot view** instead of the Cartesian chart and the outer ring gauges:
  - Time is the angle, clockwise from 12 o'clock, 60 s to a revolution. A profile planned above 60 s, or a shot that runs past 60 s, uses 120 s to a revolution.
  - Pump flow (inner ring) and pressure (outer ring) are solid fills that grow outward on fixed scales.
  - The profile's plan is a dim track in the same colour: the target the controller applied behind the head, and the planned phases ahead of it. The shot paints over it.
  - A rim track shows elapsed and planned time, with a gap every 5 s and a pip at each phase change.
  - The centre shows pressure, flow, the shot timer, and one stop control that becomes the check when the shot ends. It does what the status screen's pause and check buttons do.
- The progress status display mode (the default) is unchanged. There is no new setting: the existing web UI option that chooses chart mode chooses this view.
- The stack monitor's line on the serial log also reports the UI task.
- A build flag for the bench, off by default, replaces the measured pressure and flow with a scripted curve so the view can be seen on a machine that cannot pull a shot.

Runs on the display only. `PROTOCOL_VERSION` does not change. No controller, web UI or bridge code changes.

Out of scope:

- Temperature, weight, phase names and limit lines on the view.
- Anything past 120 s (the timer keeps counting; the dial stops).
- A way to switch between the radial and the Cartesian chart, and any change to progress mode.
- Displays that are not 480×480: they keep upstream's chart.
- Anti-aliasing of the dial.

Upstream candidate: possibly, as an alternative chart for round panels. Not sent from here.

## Capabilities

### New Capabilities
- `shot-view`: what the display's status screen shows for a running and a finished shot in chart mode: the radial view's mapping, its plan track, its numbers and stop control, when it shows, and what it holds and costs.

### Modified Capabilities

None. The flight recorder, boiler telemetry and the error path are untouched; `shot-view` states that an error replaces the view as it replaces the status screen today.

## Impact

- New: `src/display/ui/default/RadialShotModel.h` (samples, mapping, plan and the rasteriser; no LVGL or Arduino types), `src/display/ui/default/RadialShotView.{h,cpp}` (the LVGL part), `test/test_radial_shot/`, `scripts/shot_view_simtest.py`.
- Edited upstream files: `src/display/ui/default/DefaultUI.cpp` (one include, one call), `platformio.ini` (the native suite's line in the comment). See design.
- Edited fork files: `src/display/plugins/StackMonitorPlugin.cpp`, `sim/SimConsole.cpp`, `sim/README.md`, `FORK.md`.
- Memory: one 460,800-byte buffer in PSRAM and about 5 KB of samples, allocated once the first time the view shows and kept.

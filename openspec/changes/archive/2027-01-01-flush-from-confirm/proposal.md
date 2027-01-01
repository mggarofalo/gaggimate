## Why

The owner: "'flush recommended' should come with a CTA and a warning to ensure the drip tray is in place and no portafilter is engaged".

"Flush recommended" is one of upstream's pre-brew warnings. When a start from brew mode asks for confirmation, the touch screen's overlay and the web UI's dialog list it with the others and offer two answers: back, or start anyway. To flush, the owner has to go back and find the flush (a long press on the start button; a button on the web dashboard). Nothing says what a flush needs: it runs the pump through the group head at full power, so the drip tray has to be in place and a portafilter with coffee in it must not be locked in.

## What Changes

- When the confirm step lists "Flush recommended", it also offers a third answer, "Flush", and shows one line beside it: "Drip tray in place, no portafilter". This is on the touch screen's overlay and in the web UI's dialog.
- "Flush" starts the existing flush (`Controller::onFlush`, the same code path as the long press and the dashboard button) and closes the confirm step on every UI. No brew starts. When the flush ends the display is back on the brew screen, and the web UI on the dashboard, with the flush warning cleared, as after any flush.
- One tap, no second confirmation: the line is on screen before the tap, and a flush by mistake is 5 s of water (the setting's default) that the owner can stop.
- When "Flush recommended" is not listed (not pending, or its level is ignore), the confirm step is as before.

Runs on the display and in the web UI. `PROTOCOL_VERSION` does not change. No controller code changes.

Out of scope:

- Showing the confirm step for a flush that is only at warn level. Upstream asks for confirmation only when some warning is at error level; "Flush recommended" defaults to warn, so by default it is listed, with the button, only when another warning (for example the steam valve reminder) asks for the step. Setting its level to error shows the step, and the button, before every brew that follows a shot without a flush.
- Where flush and refill buttons live on the idle screens (being designed separately).
- Regenerating the EEZ screens (see design).

Upstream candidate: the web part possibly. The touch screen part is built around the generated screens and would be done in EEZ Studio upstream.

## Capabilities

### New Capabilities
- `flush-from-confirm`: the flush answer and its caution on the pre-brew confirm step.

### Modified Capabilities

None.

## Impact

- New: `src/display/ui/default/FlushPrompt.h` and `.cpp` (the button and the line, built in code on the generated overlay).
- Edited upstream files: `src/display/ui/default/DefaultUI.cpp` (one call), `web/src/pages/Home/BrewConfirmModal.jsx` and `BrewConfirmHost.jsx`, the eight `web/src/locales/*/messages.po`; See design.

## Context

The display is 480 × 480 and round. The generated screens draw a ring of dial ticks whose inner edge is about 206 px from the centre, the title at the top, and the start control at the bottom centre (240, 372). EEZ Studio creates a screen's objects when it is shown and deletes them when another is shown, and its tick code rebinds some flags on every pass. The fork already builds over generated screens in code (`PairingOverlay.cpp`, and the radial shot view in another open change).

The brew page's profile row holds, in one flex row 360 px wide, an image button that opens the profile list (`objects.profile_select_button`), the profile's name, and an image button that opens the adjust view (`objects.settings_button`).

## Decisions

**Where things sit is one table in `HomeControlsModel.h`.** The side buttons' centres are 158 px from the centre of the glass, 36° apart: profile at −36° from 3 o'clock, adjust at 3 o'clock, standby at +36°, and Flush at 9 o'clock. A button is drawn 60 px across, with the generated 40 px glyph inside, and takes touches 64 px across. These are the synthesis's numbers (`view.js`). The outermost touch edge is 190 px from the centre, 16 px inside the ticks; neighbouring touch circles are 34 px apart; standby is 133 px from the start control. The tests hold the table to those figures, so moving the rail in (the synthesis's fallback is 150 px if the panel's edge reads badly) is a change to one constant and the test's expectations.

**Which control is live when is one function, `look()`.** It takes the page shown, whether the adjust view or the confirm overlay is up, whether a process is active and whether a flush is recommended, and gives each control one of hidden, normal, amber, or off (drawn dim, ignores taps). Standby is normal on every page even while a process is active: `action_on_standby` ends the process and is the design's one way to stop everything.

**The buttons call the generated actions.** `action_on_profile_select`, `action_on_profile_settings` and `action_on_standby`, the functions the hidden icons and the menu's power icon call.

**The view is rebuilt when the page's screen is new, the theme changes or the number of dots changes.** It is one transparent, non-clickable container that is the last child of the page's screen, so it is deleted with the screen; a delete handler clears the view's pointers. `update()` is called once per UI pass after the screen change has been handled.

**Hiding the generated icons.** `update()` sets the hidden flag on the two image buttons and centres the profile's name while the brew page is up. The generated tick code binds the visibility of their parents, not of these two objects; the simulator test checks that they stay hidden over several passes. The row keeps its width, and the view draws above it.

**Dots come from `mode_menu::offered`.** One per page, in page order; the lit one is the shown page, and none is lit on a page the swipe no longer offers. They are dim whenever `ModeSwipe.cpp` would ignore a swipe.

**Flush is in the model, not on the glass.** The view builds a button only for a control it has an action for. The change that adds the flush caution adds that action.

## Upstream files edited

- `src/display/ui/default/DefaultUI.cpp`: one include and one call in `loop()`, after the screen change is handled. The state it passes (`brewScreenState`, `brewConfirmVisible`) is private to `DefaultUI`.
- `sim/SimConsole.cpp`, `sim/README.md`: the `home` command prints what the view shows and where, so a script can tap it.
- `platformio.ini`: the new suite's line in the comment above `[env:native]`.

## Risks

- **A regenerated EEZ UI** that renames `profile_select_button`, `settings_button` or `profile_name`, or starts driving their hidden flags, breaks the hiding; the simulator test shows it. The buttons themselves depend only on the three action functions.
- **The panel's edge.** The synthesis lists what must be tried on the real panel: the hit rate at the four side positions, how often adjust is hit for standby, and whether the dots can be read at arm's length. None of that can be shown in the simulator.
- **Standby by accident.** It sits 133 px from start and is live during a process. A stray tap stops heating or a running pump; nothing is lost that one tap does not bring back. The touch guards follow in their own change.
- **The glyphs are the generated 40 px images, unscaled.** The synthesis drew them at about 30 px. LVGL 8.4 draws nothing for a zoomed alpha-only image, which is what these are, so the buttons look a little heavier than the mockup until smaller images exist.

## Why

The mode swipe as first built (change `mode-swipe`, same branch, not yet merged) put the modes in the menu's order, brew, steam, water, grind, and wrapped round. Two designers and a synthesis (`gm-home-ux-synthesis`) then laid the idle screens out as pages side by side with brew in the middle, and the owner took that layout: "other than that, looks great."

- With steam as brew's neighbour on one side only and no wrap, steam is at an end: one direction from brew reaches it, and nothing lies beyond it.
- Wrapping hides where the ends are. Page dots (a later change) need ends.

The synthesis also proposed that a swipe to Steam should not heat. The owner decided otherwise: "brew/steam/water can always heat by default; standby is the heater-off mode." So a swipe still changes mode as the menu's icon does.

## What Changes

- The pages a swipe moves between are, from left to right: Grind (when offered), Water (not on a dual-boiler machine), Brew, Steam. A swipe left shows the page to the right, a swipe right the page to the left.
- No wrap: a swipe at an end does nothing.
- Unchanged: which modes are offered, that the swipe calls the menu icons' functions, when a swipe is ignored, and the move to brew from a page that is not offered.

Runs on the display only. `PROTOCOL_VERSION` does not change. No controller code changes.

Out of scope: the home controls (side buttons, page dots), touch guards, and what opening the menu does. Each is its own change.

Upstream candidate: with `mode-swipe`, as one commit.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `mode-swipe`: the order of the pages, and no wrap-round.

## Impact

- `src/display/core/ModeMenu.h` (the order, `afterSwipe`), `test/test_mode_menu/`, `scripts/mode_swipe_simtest.py`, the FORK.md entry. No upstream file is edited beyond those `mode-swipe` already edits.

## Context

`mode_menu::offered` returns the modes the menu shows, and `mode_menu::afterSwipe` the mode a swipe leads to. The menu effect in `DefaultUI.cpp` uses only the list's count, so the list's order is the swipe's alone.

## Decisions

**The list is in page order.** `offered` returns grind, water, brew, steam, leaving out grind and water by the menu's two rules. One list still serves the menu's count, the swipe, and later the page dots. Grind sits at the far left so that adding or removing a grinder does not move brew's two neighbours.

**`afterSwipe` stops at the ends.** It returns the shown mode itself when there is no page in that direction, and `ModeSwipe.cpp` already does nothing when the target is the shown page.

**A swipe left shows the page to the right.** The page follows the finger, as on a phone. From brew, left is steam and right is water.

**Dual boiler:** brew and steam, with grind to the left of brew when Smart Grind is on. Unchanged in kind from `mode-swipe`; not run on a dual-boiler mock.

## Upstream files edited

None beyond `mode-swipe`'s.

## Risks

- **Steam by accident.** One swipe left from brew still enters steam mode and heats. The owner chose this; standby, to be one tap away on every page in the home-controls change, is the way to stop heating. A swipe right from brew now reaches water, which heats to the water target and pumps nothing.

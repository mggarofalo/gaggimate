## 1. Refactor (behaviour unchanged)

- [ ] 1.1 `src/display/core/ModeMenu.h`: the modes the menu offers, in order; `DefaultUI::offeredModes()`; the menu effect takes its icon count from it; `test/test_mode_menu/` pins the list to the menu's two rules

## 2. The swipe

- [ ] 2.1 `mode_menu::afterSwipe` (next, previous, wrapping, brew from a mode not offered) with its tests in `test/test_mode_menu/`
- [ ] 2.2 `src/display/ui/default/ModeSwipe.{h,cpp}` applies it; `action_on_screen_swipe` calls it for left and right
- [ ] 2.3 Simulator: `swipe`, `modes` and `altrelay` on the console; `scripts/mode_swipe_simtest.py` covers the order both ways, Grind on and off, a running process, standby, the menu and swipe up

## 3. Checks and bookkeeping

- [ ] 3.1 FORK.md lists the new paths and edited upstream files; the suite is named in `platformio.ini`
- [ ] 3.2 The checks in FORK.md under "CI"; `openspec validate mode-swipe --strict`

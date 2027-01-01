## 1. The rules

- [ ] 1.1 `src/display/core/TouchGuard.h`: the travel of a press and the settle time; `test/test_touch_guard/` covers the limit's edge, there-and-back, and the `millis()` wrap

## 2. Applying them

- [ ] 2.1 `src/display/ui/default/TouchGuards.{h,cpp}`: the input hook and the watch on what appeared; `DefaultUI` installs it
- [ ] 2.2 The seven actions ask `settled()`
- [ ] 2.3 Simulator scripts: waits where they tap a commanding control after a screen change; new checks for a short drag, a swipe that changes nothing, a tap with a little movement, and taps before and after the settle time

## 3. Checks and bookkeeping

- [ ] 3.1 FORK.md lists the new paths and edited upstream files; the suite is named in `platformio.ini`
- [ ] 3.2 The checks in FORK.md under "CI"; `openspec validate touch-guards --strict`

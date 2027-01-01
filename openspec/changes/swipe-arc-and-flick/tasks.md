## 1. The record

- [ ] 1.1 `scripts/touch_guards_simtest.py` slides along the pairing panel's switch; FORK.md says a slide toggles nothing

## 2. The swipe

- [ ] 2.1 A slanting drag is judged until it has a direction or lifts, and is logged at the lift; tests
- [ ] 2.2 A drag that lifts with no direction is judged where it was heading (`swipe::carried`); the log line and the simulator's `touch` say so; tests
- [ ] 2.3 The simulator's `swipe` can lift on its last move; `scripts/mode_swipe_simtest.py` pins an arc and what flicks do

## 3. Checks and bookkeeping

- [ ] 3.1 FORK.md: the arc, the flick, and the read gap to expect
- [ ] 3.2 The checks in FORK.md under "CI"; `openspec validate swipe-arc-and-flick --strict`

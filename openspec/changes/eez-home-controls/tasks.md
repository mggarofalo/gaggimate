## 1. Before

- [x] 1.1 The mode swipe's table no longer repeats `screenForMode` (a refactor of its own)
- [x] 1.2 A trial of the whole move on a throwaway commit: what can be made pixel-identical (`note-2-trial.md` in the worker's handoff)
- [x] 1.3 `scripts/home_controls_simtest.py --shots` on the unchanged build

## 2. The move (no behaviour change)

- [ ] 2.1 `fork_edits.py`: `home_controls`, with the rail, its clearance checks and the two hidden icons; the screens regenerated
- [ ] 2.2 `HomeControlsModel.h` gives `flags()` and loses the geometry of the buttons; host tests follow; `DefaultUI` sets the three flags; `action_on_flush_ask`
- [ ] 2.3 `HomeControls.{h,cpp}` shrink to the page icons; the simulator console reads the generated buttons
- [ ] 2.4 `scripts/home_controls_simtest.py --shots` passes as before; screenshots compared in three themes

## 3. Keeping it

- [ ] 3.1 FORK.md, `docs/eez-ui.md`, the purpose line of `openspec/specs/home-controls/spec.md`

## 4. Checks

- [ ] 4.1 The checks in FORK.md under "CI"; `regenerate.py --check`; `fork_edits.py --check --upstream master`; `openspec validate eez-home-controls --strict`

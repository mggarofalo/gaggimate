## 1. Before

- [x] 1.1 `scripts/refill_simtest.py --shots` on the unchanged build: the result and the screenshots to compare with

## 2. The move (no behaviour change)

- [ ] 2.1 `scripts/eez/fork_edits.py` with the refill notice as its first edit; `--check` and `--check --upstream`; the project edited by it and the screens regenerated
- [ ] 2.2 `DefaultUI::updateState` sets the two flags; `RefillNotice.{h,cpp}` deleted; the simulator console reads the generated widget
- [ ] 2.3 `scripts/refill_simtest.py --shots` passes as before; screenshots compared pixel by pixel and any difference explained

## 3. Keeping it

- [ ] 3.1 CI runs `fork_edits.py --check`
- [ ] 3.2 `docs/eez-ui.md`, FORK.md, the purpose line of `openspec/specs/boiler-refill/spec.md`

## 4. Checks

- [ ] 4.1 The checks in FORK.md under "CI"; `regenerate.py --check`; `openspec validate eez-refill-notice --strict`

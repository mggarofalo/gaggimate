## 1. Before

- [x] 1.1 `scripts/flush_prompt_simtest.py` covers the confirm step; it passes on the unchanged code, with screenshots

## 2. The move (no behaviour change)

- [ ] 2.1 `fork_edits.py`: the edit, with its stop when upstream already uses the checked state; the screens regenerated
- [ ] 2.2 `action_on_flush_confirm`, `action_on_flush_back`, `DefaultUI::takeFlushPress` and the two flags; `FlushPrompt.{h,cpp}` and `TouchFlush.h` deleted; `ARM_MS` gone
- [ ] 2.3 `scripts/flush_prompt_simtest.py --shots` and `valve_reminder_simtest.py --shots` pass as before; screenshots compared pixel by pixel, dark and light theme

## 3. Keeping it

- [ ] 3.1 FORK.md, `docs/eez-ui.md`, the test's comments

## 4. Checks

- [ ] 4.1 The checks in FORK.md under "CI"; `regenerate.py --check`; `fork_edits.py --check --upstream master`; `openspec validate eez-flush-prompt --strict`

## 1. Before

- [x] 1.1 `scripts/valve_reminder_simtest.py --shots` on the unchanged build

## 2. The move (no behaviour change)

- [x] 2.1 `fork_edits.py`: the bitmap, the widget and the field; the screens regenerated; the generated image's bytes are those of `warning_icons.c`
- [x] 2.2 `DefaultUI::updateWarnings` sets the field; `WarningRowIcons.{h,cpp}` and `warning_icons.{c,h}` deleted; `svg_icons.py` no longer makes them or reads a generated file's size; the simulator console reads the generated icon
- [x] 2.3 `scripts/valve_reminder_simtest.py --shots` passes as before; screenshots compared pixel by pixel

## 3. Keeping it

- [x] 3.1 FORK.md, `docs/eez-ui.md`

## 4. Checks

- [x] 4.1 The checks in FORK.md under "CI"; `regenerate.py --check`; `fork_edits.py --check --upstream master`; `openspec validate eez-warning-row --strict`

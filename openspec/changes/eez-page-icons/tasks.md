## 1. Before

- [x] 1.1 `scripts/home_controls_simtest.py --shots` on the build before this change, and the three-theme screenshots

## 2. The move (no behaviour change)

- [ ] 2.1 `fork_edits.py`: `page_icons` with the row, the bitmaps, the three colours and the row's clearance checks; the screens regenerated; the generated images' bytes are those of `page_icons.c`
- [ ] 2.2 `HomeControls.{h,cpp}` and `page_icons.{c,h}` deleted; the model and its host tests lose the page icon layout; the simulator console reads the generated icons
- [ ] 2.3 `svg_icons.py` keeps the renderer and its self-test; CI runs the self-test
- [ ] 2.4 `scripts/home_controls_simtest.py --shots` passes as before, with and without `--refill`; screenshots compared in three themes

## 3. Keeping it

- [ ] 3.1 FORK.md, `docs/eez-ui.md`, the purpose line of `openspec/specs/home-controls/spec.md`

## 4. Checks

- [ ] 4.1 The checks in FORK.md under "CI"; `regenerate.py --check`; `fork_edits.py --check --upstream master`; `openspec validate eez-page-icons --strict`

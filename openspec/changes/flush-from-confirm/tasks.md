## 1. Touch screen

- [ ] 1.1 `src/display/ui/default/FlushPrompt.{h,cpp}`: the "Flush" button and the caution under the generated overlay, shown when the flush warning is listed; `DefaultUI::updateWarnings` calls it
- [ ] 1.2 Simulator run with stills: offered with the flush pending, flush runs and returns to the brew screen, not offered afterwards

## 2. Web UI

- [ ] 2.1 `BrewConfirmModal` and `BrewConfirmHost`: the button and the caution; `npm run i18n:extract`

## 3. Checks and bookkeeping

- [ ] 3.1 FORK.md lists the new paths and edited upstream files
- [ ] 3.2 The checks in FORK.md under "CI"; `openspec validate flush-from-confirm --strict`

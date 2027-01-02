## Why

The "Flush" answer on the brew page's confirm step and the flush caution are built in code over the generated screens. `FlushPrompt.cpp` (193 lines) creates a button and a label inside upstream's confirm step, moves upstream's back and start buttons with positions copied from the generated `screens.c` (`ROW_Y`, `GENERATED_X`), builds a panel that repeats the step's size and title row (`PANEL_SIZE`, `TITLE_Y`), finds all of it again by tags, and recolours it for the theme. Its `ARM_MS 700` repeats `SETTLE_MS` of the touch guards. With `scripts/eez/fork_edits.py` these widgets can be part of the design, placed by reading upstream's own widgets.

## What Changes

- `fork_edits.py` gains one edit: in upstream's `confirmDialog`, a "Flush" button and the caution; on the brew page, the caution on its own (`flushPrompt`: title, sentence, back, "Flush"). Every place that used to repeat a generated position is read from upstream's widget in the project: the row, the step's size, the title's place, the back button's image and size.
- Upstream's back and start buttons keep their places and get a style for their checked state that shifts them 45 px apart; the project checks them while a flush is offered. No code moves them.
- Two flags (`ui_flags.flush_offered`, `ui_flags.flush_prompt`) and two actions (`onFlushConfirm`, `onFlushBack`), implemented in `eez/actions.cpp`.
- The 0.7 s in which a press on "Flush" does nothing uses `touch_guard::settled` and `SETTLE_MS`; `ARM_MS` goes.
- Deleted: `src/display/ui/default/FlushPrompt.{h,cpp}` and `TouchFlush.h`.
- **No behaviour changes.** `scripts/flush_prompt_simtest.py`, extended first to cover the confirm step (25 checks, passing on the old code), passes before and after, and the screenshots are compared.

Runs on the display only. `PROTOCOL_VERSION` does not change.

Upstream candidate: no.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `design-project-edits`: the flush answer and the flush caution are part of the generated brew page; an edit may give one of upstream's widgets a state and a style for it.

## Impact

- `eez-ui/gaggimate.eez-project` and the generated `src/display/ui/default/eez/` (`screens.{c,h}`, `structs.h`, `actions.h`, `ui.{c,h}`).
- `src/display/ui/default/eez/actions.cpp` (hand-written), `DefaultUI.{h,cpp}`; three files deleted.
- `scripts/eez/fork_edits.py`, `scripts/flush_prompt_simtest.py` (comments), FORK.md, `docs/eez-ui.md`, the purpose line of `openspec/specs/flush-from-confirm/spec.md` if it names the module.

## Context

Upstream's confirm step is a 380 px disc (`confirmDialog`) with a title at -140, a list, and back and start at -50 and +50 on the row at 130. The fork offers "Flush" between them when the list has "Flush recommended", with a caution above the row, and shows the caution alone as a disc of the same size (`DefaultUI::askFlush`).

## Decisions

**Upstream's two buttons are shifted by a state style, not moved by code.** LVGL widgets in the project have fixed positions; nothing binds a position to an expression. A widget's checked state can be bound, though, and a style can apply to that state only. So `confirmBackButton` and `confirmIgnoreButton` get `checkedState: ui_flags.flush_offered` and, for the checked state, `translate_x` of -45 and +45. They stay where upstream puts them and the design says how far they move out; the only number is the fork's own (45), and upstream's 50 and 130 are written nowhere in the fork. LVGL applies a translation to the object's real coordinates, so the press area moves with the picture (the test checks both).

An image button also picks its image by state. Neither button has a checked image, and LVGL falls back to the released one (`lv_imgbtn.c`, `suggest_state`), so the pictures do not change. Neither is checkable, so a tap does not toggle the state.

This is the one edit that is not a pure addition: on each of the two widgets it adds two keys and changes `checkedStateType` from `literal` to `expression`. The alternatives were worse. Code that moves the buttons must know where they are. A second pair of buttons for the three-button row duplicates upstream's two and needs code to hide the originals. Putting all three in a flex row restructures upstream's step. The spec's rule on additions is amended to allow exactly this.

**Places are read from upstream's widgets by the script.** The flush button's row is `confirmBackButton`'s `top`; the caution disc's size is `confirmDialog`'s width and its radius half of that; its title's place is the step's title's; its back button takes the image, size and flags of the step's back button. If upstream moves the row, rerunning the script moves the fork's widgets with it.

**One action for both "Flush" buttons, one for back.** `action_on_flush_confirm` asks `DefaultUI::takeFlushPress()`, which refuses within `SETTLE_MS` of the button appearing and closes the caution if it is the one up, and then starts the flush as before. `action_on_flush_back` closes the caution. Both buttons act on PRESSED, as before (a hold flushes while held when the flush duration is 0).

**The guard keeps its own clock.** `DefaultUI` notes when `flush_offered` or `flush_prompt` turns on, in `updateState`, the pass that shows the button (as `FlushPrompt.cpp` noted it when it showed the button), and `takeFlushPress` compares with `touch_guard::settled`. The touch guards' shared clock would also work for the common case, but it is restarted only by a new screen or the confirm step, found by a 50 ms poll, and restarting it from here would make "start anyway" ignore taps in a case where it does not today.

**The caution disc is created once and hidden.** The old one was deleted and rebuilt at each opening to pick up the theme; the generated code recolours what exists when the theme changes. It is placed after the refill notice among the brew page's children, so it still covers the notice, and the home controls, which are built later and so lie above it, are hidden while it shows, as before.

## Upstream files edited

- `eez-ui/gaggimate.eez-project`: additions, and the state on two of upstream's widgets described above, all by the script. Generated files regenerated.
- `src/display/ui/default/eez/actions.cpp`: two new actions; `startTouchFlush` becomes local to the file.
- `src/display/ui/default/DefaultUI.{h,cpp}`: the fork's two calls in `updateState` become two flags and the clock; `takeFlushPress`.

## Risks / Trade-offs

- Upstream gives the two buttons a checked state or a checked style of its own → the script overwrites it; `--check --upstream` cannot tell. The script stops if either already has a checked state that is not the fork's.
- Upstream removes or renames `confirmDialog` or its buttons → the script stops and names the widget.
- A Studio version that drops `translate_x` for LVGL 8 → the check or the build fails at regeneration, not on the display.

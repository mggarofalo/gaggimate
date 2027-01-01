## Context

The generated start control calls `action_on_flush` on a long press. `action_on_flush` starts the flush (`Controller::onFlush`) and tells the UI the finger holds it (`onTouchFlushStart`, for a flush duration of 0). `flush-from-confirm` passes that same function to its two panels as what "Flush" does. So one name means both "the owner held start" and "pump now".

## Decisions

**Split the name.** `startTouchFlush(lv_event_t *)` in `actions.cpp` gets the old body and is what the caution's Flush runs. `action_on_flush`, which only the generated long press calls, becomes `controller.getUI()->askFlush()`. The generated file cannot be edited to call something else, so the generated name keeps the generated meaning, "the start control was held".

**The Flush button calls `askFlush()` too.** `HomeControls.cpp` gives the Flush entry of its table an action, and the view builds the button. Its glyph is the generated 20 px droplets image, the one the warning row uses; its caption is a 14 px label under it.

**Hold-to-flush (flush duration 0).** The hold on start opens the caution and the owner then presses and holds the caution's Flush, which `flush-from-confirm` already supports. One hold cannot both ask and pump.

**The caution counts as a confirmation for the controls and the swipe.** `DefaultUI` passes `brewConfirmVisible || flushPromptVisible` where it passed `brewConfirmVisible`, so the controls hide and do not draw over the panel, and `ModeSwipe.cpp` ignores a swipe. Without the second, a swipe would change the page under an open question and the caution would close by itself.

**Settle time.** `action_on_flush` keeps its settle check from `touch-guards`, so a hold in the first 0.7 s of the page opens nothing; the caution has its own 700 ms before its Flush takes a press.

## Upstream files edited

- `src/display/ui/default/eez/actions.cpp`: `action_on_flush`'s body; new `startTouchFlush`, declared in the new `src/display/ui/default/TouchFlush.h` because `actions.h` is generated.
- `src/display/ui/default/DefaultUI.cpp`: the two arguments to `flush_prompt` (fork lines from `flush-from-confirm`) and the state passed to `home_controls::update`.

## Risks

- **The owner's hold no longer pumps by itself.** Intended, and said in the proposal. The hardware button still flushes directly.
- **The glyph is small** (20 px in a 60 px disc) next to the 40 px glyphs on the right. The caption carries the meaning.
- **A regenerated EEZ UI** that binds the start control's long press to another action would bypass the caution; the simulator test shows it.

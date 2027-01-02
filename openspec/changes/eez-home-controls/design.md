## Context

Four controls on a rail inside the ring of dial ticks: adjust at 3 o'clock, profile one step (36°) above, standby one step below, Flush at 9 o'clock. Standby is on all four mode pages, the others on the brew page. Looks: hidden, normal, amber (Flush while a flush is recommended), off (dim, no taps, while a process runs; standby stays live).

## Decisions

**Rules in C++, looks in the project** (the orchestrator's choice, option B of the synthesis). `HomeControlsModel.h` keeps `State`, `look()` and `showsControls()` and gains `flags()`, which gives the three facts the project binds: shown, waiting, flush amber. `DefaultUI` sets them where it called `home_controls::update`. The alternative, the rules as expressions in the project, would leave a simulator test run by hand as their only check, and as proposed would have bound to `ui_flags.active`, which on a dual-boiler machine's steam and water pages is not the fact the controls use (`controller->isActive()`).

Which control waits for a process is said twice in different words: `look()` gives `Off` for profile, adjust and Flush, and the script's table marks the same three as waiting, which is what puts the disabled state on them. The simulator test checks that the two agree (only standby live while water runs). Four flags, one per control, would remove the second statement at the cost of a flag per control for a rule that has one exception.

**The rail is in the script, with its checks.** `home_controls` holds the radius and the step, computes the centres with `floor(x + 0.5)` (as the host test's `lround` did), and checks on every run, so also in CI's `--check`: each touch area at least 10 px inside the ticks, 30 px between touch areas, standby 130 px from the start control. These are the host test's assertions with the same margins.

- The start control is upstream's `startButton`: (240, 370). The model said 372.
- Where the ticks end is not in the project. Hand-written `action_on_meter_draw` draws them inside the meter's content box: half the meter (250), less LVGL's default theme padding and border for a plain object (16 and 2), less 2, less the tick's length (25): 205. The screenshots agree: ink starts at radius 205. The model said 206. The script stops if the meter's size or tick length are no longer the ones this was worked out for.

**Looks as state styles.** The disc is a panel: CardShade with a 2 px BorderShade border; pressed, BorderShade; checked (Flush only, bound to `ui_flags.flush_amber`), a Warning border; disabled (all but standby, bound to `ui_flags.home_controls_waiting`), 30 % opacity. The glyph and Flush's caption carry their own checked binding for the amber ink, since a child does not take its parent's state. A disabled object takes no press and lets it fall to what lies beneath, exactly as the non-clickable one did (`lv_obj_hit_test`, `lv_obj_pos.c`). `flags()` gives amber only when Flush is live, so amber and off never combine, as `look()` never returned both.

**A button is 64 px, drawn 60.** The old disc was 60 px with its click area extended by 2. In the project the object is the 64 px touch area and `transform_width`/`transform_height` of -2 draw it 60 px, so neither number is in C++ and upstream's `action_on_screen_load` needs no line for it.

**One box per page, as before.** `brewHomeControls` and its three siblings are 480 px boxes that take no touches, hidden by `!ui_flags.home_controls`; the buttons are their children. They come after the fork's other widgets among the screen's children, so they lie above the refill notice, as the code-built ones did by moving to the front on every pass. "Shown" includes "no animated screen load under way", which the old code checked itself.

**Upstream's two icons are hidden in the project.** `profileSelectButton` and `settingsButton` get the literal hidden flag and `profileName` `text_align: CENTER`. Deleting them would break upstream's `action_on_screen_load`, which names them. Like the flush answer's checked state this sets something on a widget of upstream's; the script stops if upstream hides either by a rule of its own or aligns the name otherwise.

**Flush keeps the droplets glyph it has, and that stays a wart.** It is upstream's 20 px image for the flush warning. A bitmap of the fork's own would have to be rendered from the SVG by the fork's renderer, which reproduces upstream's image closely but not exactly (`svg_icons.py --self-test`: a pixel differs by up to 15 of 255), so the glyph would change, which this change must not do. Copying upstream's image under another name would not separate the two either. A glyph of its own for Flush is a visible change for another time. The Flush button does get an action of its own (`onFlushAsk`): upstream's `onFlush` also waits for the touch guards' settle time, which this button does not today.

## Upstream files edited

- `eez-ui/gaggimate.eez-project`: by the script. Generated files regenerated.
- `src/display/ui/default/eez/actions.cpp`: one new action.
- `src/display/ui/default/DefaultUI.cpp`: the fork's block in `loop()`.

## Risks / Trade-offs

- A state style behaves differently on the panel than in the simulator → both run the same LVGL and the same generated code; the pressed look is the one thing not compared by screenshot.
- Upstream changes its meter → the script stops and says to measure again.
- The intermediate state, buttons generated and page icons still built in code, is two boxes on each page → each is hidden by the same rule in the same pass; the next change removes the code-built one.

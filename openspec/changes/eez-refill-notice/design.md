## Context

`RefillNotice.cpp` (103 lines) built a panel and three labels as a child of a generated screen the first time a refill ran there, found it again by a tag in `user_data` because the flow can delete and rebuild a screen, restyled it for the theme each time it showed, and hid it in between. The generated code does all of that for its own widgets: it creates them with the screen, recolours them on a theme change and drives their hidden flags from expressions over `ui_flags`.

## Goals / Non-Goals

**Goals:** the notice's widgets and layout live in the project; code keeps only the two facts; the move is not visible; the project edit survives a rebase.

**Non-Goals:** changing the notice; moving any other overlay; running EEZ Studio in CI.

## Decisions

**Edits to the project are a script, and object ids are derived, not random.** `fork_edits.py` builds each fork object in Python and puts it into the project by id: replaced if it is there, added at the end if not. Ids are version 5 UUIDs of the object's place in the fork's additions (`refillNotice/panel`, `refillNotice/Brew`, …) under a fixed namespace. They are new (no copy of an upstream id) and unique, and because they are the same on every run, running the script on upstream's project reproduces the committed file exactly, which `--check --upstream <commit>` verifies. With random ids each run would give a different file and that check could not exist. *The orchestrator asked for fresh UUIDs; this keeps what that is for (no id shared with another object) and adds reproducibility. Mine to defend.*

Alternatives: a written recipe (nobody can run prose, and it drifts); a JSON patch file (breaks when upstream reorders or inserts, since it addresses by index); a three-way merge of the JSON (possible, but a wrong merge is only found by looking at the screen).

**A user widget, placed three times.** The layout is written once. Each placement has an identifier (`brewRefillNotice`, …) so the simulator console can report what is really on the screen.

**Visibility by flags, as upstream's own widgets.** `UIFlags` gains `refilling` and `standby_follows_refill`; the placements are hidden by `!ui_flags.refilling` and the third line by `!ui_flags.standby_follows_refill`. `DefaultUI::updateState` sets both where it sets the other flags. The alternative, code toggling the hidden flag of `objects.brew_refill_notice` and its two siblings, keeps "which objects" in code; with flags the code states facts and the design says what they show.

The generated tick drives the flags of the screen that is up only. A page that comes up during a refill gets its tick in the same pass of `DefaultUI::loop`, before LVGL draws (`handleScreenChange`, then `ui_tick`, then `lv_task_handler`), so no frame shows it without the notice. The old code set all three pages every pass.

**Same pixels, same taps.** The panel keeps LVGL's default flags without SCROLLABLE and stays clickable, so it still takes the taps meant for what it covers. The box a user widget is placed in is a second object; it is not clickable, so the few pixels outside the panel's round corners pass taps through as before. The text colour moves from the panel (inherited) to each label, which is how upstream's labels carry it.

**Order among the screen's children.** The old panel was created at the first refill, so it was above the home controls, which are built when the page first shows; the generated one is created with the screen and is below them. They do not overlap (the panel is 296 px wide between the rim buttons; the page icons are above it), and the screenshots confirm it.

## Upstream files edited

- `eez-ui/gaggimate.eez-project`: the widgets have to be in the design to be generated. Additions only, made by the script.
- `src/display/ui/default/eez/*` (generated): regenerated, not edited.
- `src/display/ui/default/DefaultUI.cpp`: the fork's three calls in `updateState` become two flag assignments; one include goes.
- `.github/workflows/fork-ci.yml` is the fork's own.

## Risks / Trade-offs

- Upstream renames `BrewScreen`, `WaterScreen`, `GrindScreen` or `UIFlags` → the script stops with the name it could not find; nothing is written.
- Upstream adds a widget over the same place → no conflict in the file, since both only add; the notice still covers it, being later in the screen.
- `ui.c` changes by about 2,000 lines on any widget change (the flow definition is one byte array) → never merged by hand; regenerate.
- The owner opens the project in Studio and saves → Studio may order a fork object's keys differently. The script would then rewrite them in its order; nothing is lost.

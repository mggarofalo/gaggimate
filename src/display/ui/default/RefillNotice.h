#ifndef REFILLNOTICE_H
#define REFILLNOTICE_H

#include <lvgl.h>

// What the brew, water and grind screens say while the boiler refill runs (openspec/specs/boiler-refill/spec.md):
// "Refilling boiler", "Keep the steam valve closed", and "Standby follows" while standby waits for it. Built in code
// over the middle of the generated screen, between the side buttons. Call from the UI task only.
namespace refill_notice {

// Shows or hides the notice on `screen`, one of the generated mode screens. Does nothing while it is null (not built).
void update(lv_obj_t *screen, bool refilling, bool standbyFollows);
// Whether the notice is showing on `screen`.
bool isShown(lv_obj_t *screen);

} // namespace refill_notice

#endif // REFILLNOTICE_H

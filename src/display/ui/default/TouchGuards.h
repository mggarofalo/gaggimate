#ifndef TOUCHGUARDS_H
#define TOUCHGUARDS_H

// Applies display/core/TouchGuard.h to LVGL (openspec/specs/touch-guards). Call from the UI task only.
namespace touch_guards {

// Puts itself round the touch driver's read function, so that it sees every sample and a press which travelled ends
// without a click, and starts watching when a screen or the brew page's confirmation appears. Call once LVGL has its input device and a screen; later calls do nothing.
void install();

// False for SETTLE_MS after a screen or the confirmation appeared. The actions that heat, pump, sleep or wake return
// at once when it is false.
bool settled();

} // namespace touch_guards

#endif // TOUCHGUARDS_H

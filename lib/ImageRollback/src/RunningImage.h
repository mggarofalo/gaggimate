#ifndef RUNNING_IMAGE_H
#define RUNNING_IMAGE_H

#include "ImageConfirmation.h"

// Fork (spec image-rollback): the running firmware image, as the bootloader's boot-selection sector records it, and
// the few things the firmware does to it. RunningImage.cpp holds the ESP-IDF calls and overrides the Arduino core's
// verifyRollbackLater(), so a pending image stays pending until confirm() is called. The simulator has its own
// implementation (sim/platform/running_image_sim.cpp).
namespace running_image {

using image_rollback::ImageState;

// Confirmed, Pending or RolledBack. Read from flash once, at start-up; follows confirm() afterwards.
ImageState state();
inline bool pending() { return state() == ImageState::Pending; }

// Label of the app slot this image runs from, for the log.
const char *slot();

// Marks a pending image valid, so later resets keep it. Returns whether it was pending and is now confirmed; if
// the write fails the image stays pending.
bool confirm();

// Marks a pending image invalid and restarts into the previous one. Returns only when it did not: false when the
// image is not pending (confirm() or another revert() got there first) or no other image can be booted.
bool revert();

// Calls `onDeadline` once, on the timer task, `afterMs` from now, unless cancelDeadline() or confirm() comes first.
// Does nothing when the image is not pending, and only the first call arms anything. The timer task is apart from
// the main loop, so a hang there does not stop it.
void armDeadline(uint32_t afterMs, void (*onDeadline)());
// After this returns the deadline can no longer act: if it had already fired, this waits for its callback, which
// either restarts the board or comes back.
void cancelDeadline();

} // namespace running_image

#endif // RUNNING_IMAGE_H

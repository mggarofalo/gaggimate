#ifndef FLUSHPROMPT_H
#define FLUSHPROMPT_H

#include <lvgl.h>

// The "Flush" answer on the brew screen's confirm overlay, with its caution about the drip tray and the portafilter
// (openspec/specs/flush-from-confirm/spec.md). Built in code as children of the generated overlay, so no generated
// EEZ file changes; if the screens are ever regenerated with such a button, delete this. Call from the UI task only.
namespace flush_prompt {

// Shows or hides the button and the caution. `onPress` runs when the button is pressed; it is attached when the
// button is built, so pass the same function every time. Does nothing while the brew screen does not exist.
void update(bool offered, lv_event_cb_t onPress);

// The caution on its own, over the brew screen: a title, a sentence, back and "Flush", no start. Shows or hides it.
// `onFlush` runs when "Flush" is pressed and `onBack` when back is clicked, each with `userData` as the event's user
// data; they are attached when the panel is built. The caller closes it by passing false: the panel does not hide
// itself. Does nothing while the brew screen does not exist.
void updateStandalone(bool visible, lv_event_cb_t onFlush, lv_event_cb_t onBack, void *userData);

} // namespace flush_prompt

#endif // FLUSHPROMPT_H

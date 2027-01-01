#ifndef TOUCHFLUSH_H
#define TOUCHFLUSH_H

#include <lvgl.h>

// Starts the flush for a finger on the touch screen, which holds it when the flush duration is 0. What "Flush" on the
// flush caution runs (openspec/specs/flush-from-confirm). Defined in eez/actions.cpp, whose header is generated.
void startTouchFlush(lv_event_t *e);

#endif // TOUCHFLUSH_H

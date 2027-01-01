#ifndef MODESWIPE_H
#define MODESWIPE_H

#include <lvgl.h>

// A left or right swipe on the brew, steam, water or grind screen shows the next or previous mode the menu offers,
// through the same function as a tap on that mode's menu icon (openspec/specs/mode-swipe; the order is in
// display/core/ModeMenu.h). Does nothing on any other screen, for any other direction, while a process is active, and
// while the brew screen asks for confirmation of a warning or shows the flush caution.
void modeSwipe(lv_event_t *e, lv_dir_t direction);

// The mode (MODE_* in constants.h) whose page is on the display, or MODE_STANDBY when the screen is not a mode page.
int shownModePage();

#endif // MODESWIPE_H

#ifndef MODESWIPE_H
#define MODESWIPE_H

#include <display/core/ModeMenu.h>
#include <lvgl.h>

// A left or right swipe on the brew, steam, water or grind screen shows the next or previous mode the menu offers,
// through the same function as a tap on that mode's menu icon (openspec/specs/mode-swipe). `step` is +1 for a swipe
// left (the page to the right) and -1 for a swipe right. What it does and why not is mode_menu::swipeOutcome
// (display/core/ModeMenu.h), which this applies and returns.
mode_menu::SwipeOutcome modeSwipe(int step);

// LVGL's gesture on a screen, for action_on_screen_swipe: left and right are modeSwipe, and the widget under the
// finger is not clicked as well.
void modeSwipe(lv_event_t *e, lv_dir_t direction);

// The mode (MODE_* in constants.h) whose page is on the display, or MODE_STANDBY when the screen is not a mode page.
int shownModePage();

#endif // MODESWIPE_H

#ifndef MODESWIPE_H
#define MODESWIPE_H

#include <display/core/ModeMenu.h>
#include <display/core/TouchGuard.h>
#include <lvgl.h>

// A left or right swipe on the brew, steam, water or grind screen shows the next or previous mode the menu offers,
// through the same function as a tap on that mode's menu icon (openspec/specs/mode-swipe). `step` is +1 for a swipe
// left (the page to the right) and -1 for a swipe right. What it does and why not is mode_menu::swipeOutcome
// (display/core/ModeMenu.h), which this applies and returns.
mode_menu::SwipeOutcome modeSwipe(int step);

// What a drag on the touch screen comes to. The touch guards' read wrapper (TouchGuards.cpp) calls it once for every
// press that travelled beyond a tap: on the sample that gives the drag its direction (display/core/Swipe.h), or at
// the lift when it never got one. Left and right are modeSwipe, and on a mode page the control under the finger then
// gets nothing more of the press. Up, down and diagonal are LVGL's own gesture's, as are left and right on every
// other screen. Writes the log line, and keeps it as lastDrag().
void dragJudged(const touch_guard::Press &press, lv_indev_t *touch);

// The last press dragJudged saw, as its log line had it.
struct DragReport {
    unsigned count;       // how many there have been
    const char *verdict;  // swipe::name
    const char *made;     // what came of it
    int dx, dy;           // from where the finger landed
    unsigned long ms;     // how long the press had lasted
    int samples;          // how many samples it had
    unsigned long gapMs;  // the longest time between two of them
    bool atLift;          // the direction was given at the lift, from where the finger was heading
    int stepDx, stepDy;   // the last step: from the sample before the last to the last
    unsigned long stepMs; // and how long it took
    long upMs;            // from the last sample to the read that found the finger up; -1 on a line written before
    long sinceLiftMs;     // from the lift of the press before to this one's landing; -1 when there was none
};
const DragReport &lastDrag();

// The mode (MODE_* in constants.h) whose page is on the display, or MODE_STANDBY when the screen is not a mode page.
int shownModePage();

#endif // MODESWIPE_H

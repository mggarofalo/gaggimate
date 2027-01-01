#ifndef STEAM_VALVE_REMINDER_H
#define STEAM_VALVE_REMINDER_H

#include "constants.h"

// When to remind the owner to close the steam valve before a brew (openspec/specs/steam-valve-reminder/spec.md).
// Nothing senses the valve. On a single boiler it is opened by hand in steam mode and in water mode, so having been
// in either since the last brew is taken as "may be open". A dual boiler never enters those modes.
class SteamValveReminder {
  public:
    void onModeEntered(int mode) {
        if (mode == MODE_STEAM || mode == MODE_WATER)
            pending = true;
    }
    // A start from brew mode went ahead: the owner confirmed past the reminder, or chose a level that asks nothing.
    void onBrewStarted() { pending = false; }
    bool isPending() const { return pending; }

  private:
    bool pending = false;
};

#endif // STEAM_VALVE_REMINDER_H

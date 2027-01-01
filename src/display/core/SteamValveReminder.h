#ifndef STEAM_VALVE_REMINDER_H
#define STEAM_VALVE_REMINDER_H

#include "constants.h"

// When to remind the owner to close the steam valve before a brew (openspec/specs/steam-valve-reminder/spec.md).
// Nothing senses the valve. On a single boiler it is opened by hand to steam and to draw water from the wand, so
// having entered steam mode, or run the pump in water mode, since the last brew is taken as "may be open". Entering
// water mode alone is not: it can be passed through on the way to another mode. A dual boiler has neither mode.
class SteamValveReminder {
  public:
    void onModeEntered(int mode) {
        if (mode == MODE_STEAM)
            pending = true;
    }
    void onWaterPumpStarted() { pending = true; }
    // A start from brew mode went ahead: the owner confirmed past the reminder, or chose a level that asks nothing.
    void onBrewStarted() { pending = false; }
    bool isPending() const { return pending; }

  private:
    bool pending = false;
};

#endif // STEAM_VALVE_REMINDER_H

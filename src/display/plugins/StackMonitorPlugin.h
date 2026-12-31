#ifndef STACKMONITORPLUGIN_H
#define STACKMONITORPLUGIN_H

#include <display/core/Plugin.h>

// Fork: logs the least stack three of the display's tasks have had free since boot, once a minute, so the bench can
// read their margins from the serial log (FORK.md). The tasks are the ones whose deepest paths run rarely: the BLE
// host task, the comms dispatch task (its error handler) and the flight recorder's writer (a record).
class StackMonitorPlugin : public Plugin {
  public:
    void setup(Controller *, PluginManager *) override {}
    void loop() override;

  private:
    static constexpr unsigned long PERIOD_MS = 60000;
    unsigned long lastReport = 0;
};

#endif // STACKMONITORPLUGIN_H

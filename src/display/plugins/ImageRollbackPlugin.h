#ifndef IMAGEROLLBACKPLUGIN_H
#define IMAGEROLLBACKPLUGIN_H

#include <ImageConfirmation.h>
#include <display/core/Plugin.h>

// Fork (spec image-rollback): the display's self-test of a firmware image that booted for the first time after an
// update. The rule is in ImageConfirmation.h; this plugin gathers what it looks at, confirms the image when the rule
// says so, and keeps what the previous image needs to report a rollback. It only reads what the display does
// anyway. On an image that is not pending it does nothing after setup().
class ImageRollbackPlugin : public Plugin {
  public:
    // Call first thing in setup(). A pending image not confirmed DISPLAY_DEADLINE_MS later marks itself invalid
    // and restarts into the previous image, from the timer task, so a hung setup() or main loop does not stop it.
    static void armDeadline();

    void setup(Controller *controller, PluginManager *pluginManager) override;
    void loop() override;

    // Why the display reverted its last update itself, as displayRevertReason publishes it; empty when the image
    // is not rolled back or was reverted by a reset.
    const char *revertReason() const { return image_rollback::displayWaitingKey(storedRevertReason); }

  private:
    void confirm(unsigned long now);

    Controller *controller = nullptr;
    bool pending = false;
    bool controllerRequired = false;
    bool updateCheckSucceeded = false;
    image_rollback::HealthHold hold{image_rollback::DISPLAY_HOLD_MS};
    image_rollback::DisplayWaiting storedRevertReason = image_rollback::DisplayWaiting::Nothing;
    unsigned long lastLog = 0;
};

extern ImageRollbackPlugin ImageRollback;

#endif // IMAGEROLLBACKPLUGIN_H

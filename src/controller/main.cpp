#include "main.h"
#include "ControllerConfig.h"
#include "GaggiMateController.h"

GaggiMateController controller(BUILD_GIT_VERSION);

void setup() {
    Serial.begin(115200);
    GaggiMateController::armStartupGuard(); // fork (spec image-rollback): before anything that could hang
    controller.setup();
}

void loop() { controller.loop(); }

#include "main.h"
#include <display/plugins/ImageRollbackPlugin.h>

#ifndef GAGGIMATE_HEADLESS
#include <lvgl.h>
#endif

Controller controller;

void setup() {
    Serial.begin(115200);
    ImageRollbackPlugin::armDeadline(); // fork (spec image-rollback): before anything that could hang
    controller.setup();
}

void loop() {
    controller.loop();
    delay(50);
}

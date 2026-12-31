// Fork (spec wifi-rejoin): the two Controller methods that take a display with stored credentials out of
// setup access-point mode once the home network answers. The rule for when to try is in WifiRejoin.h.
#include "Controller.h"
#include <WiFi.h>
#include <esp_log.h>

static constexpr char LOG_TAG[] = "WifiRejoin";

// Called from loop(). Starts one attempt to join the home network when the rule says so.
void Controller::retryHomeWifi() {
    if (!wifiRejoin.armed())
        return;
    if (!wifiRejoin.attemptDue(millis(), WiFi.softAPgetStationNum() > 0, updating))
        return;
    ESP_LOGI(LOG_TAG, "In setup mode with stored credentials: trying the home network again");
    // As WifiStaWatchdogPlugin::forceReassoc: a disconnect first, so the connect starts from a known state
    // whether the last attempt failed, or associated and is still waiting for an address. The credentials
    // are passed again because the disconnect at the end of the boot window cleared the driver's copy.
    WiFi.disconnect(false);
    delay(50);
    WiFi.begin(settings.getWifiSsid(), settings.getWifiPassword());
}

// Called from loop() when the station reports an address, before controller:wifi:connect goes out.
// After it the display is in the state a join at boot produces, and the event says AP=0.
void Controller::leaveAccessPoint() {
    // Not connected: the address was lost again before the loop got here. Stay in setup mode and keep trying.
    if (!wifiRejoin.armed() || WiFi.status() != WL_CONNECTED)
        return;
    wifiRejoin.disarm();
    isApConnection = false;
    // The access point's password is fixed and shown on the screen; it does not stay on the air once the
    // display is on the home network. WebUIPlugin stops the captive DNS when it sees AP=0.
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    startTimeSync();
    ESP_LOGI(LOG_TAG, "Joined the home network at %s; setup access point off", WiFi.localIP().toString().c_str());
}

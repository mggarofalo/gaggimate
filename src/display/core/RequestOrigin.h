#ifndef REQUESTORIGIN_H
#define REQUESTORIGIN_H

#include <ESPAsyncWebServer.h>
#include <WiFi.h>
#include <display/core/Controller.h>
#include <display/core/OriginPolicy.h>
#include <display/core/Settings.h>
#include <string>

// Applies origin_policy to a request: whether its Origin header names a host this device answers to.
// The server's middleware asks this for every request. A handler that is given body data before the
// middleware runs (the profile image upload, the Grind-by-Sync routes) has to ask it too.
inline bool requestOriginAllowed(AsyncWebServerRequest *request, const Settings &settings) {
    const String origin = request->header("Origin");
    if (origin.isEmpty())
        return true;
    const std::string name = settings.getMdnsName().c_str();
    // The access point's address is a routable public one, so it names this device only while the access point is up.
    // The mode is read on every request: the access point can come and go while the display runs.
    const bool accessPointUp = (WiFi.getMode() & WIFI_MODE_AP) != 0;
    const std::string accessPoint = accessPointUp ? WIFI_AP_IP.toString().c_str() : "";
    // localhost: the phone app's web view and the desktop simulator.
    return origin_policy::isAllowed(origin.c_str(), {name, name + ".local", WiFi.localIP().toString().c_str(), accessPoint,
                                                     "localhost", settings.getAllowedOrigin().c_str()});
}

#endif // REQUESTORIGIN_H

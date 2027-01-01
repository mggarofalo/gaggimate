#include "UncommandedHeatStore.h"

#include <Preferences.h>
#include <esp_log.h>

static constexpr char LOG_TAG[] = "UncommandedHeat";
static constexpr char NVS_NAMESPACE[] = "gm_heat";
static constexpr char NVS_KEY[] = "latched";

bool UncommandedHeatStore::load() {
    Preferences prefs;
    if (!prefs.begin(NVS_NAMESPACE, false)) {
        ESP_LOGE(LOG_TAG, "Could not open NVS namespace %s: an alarm stored there is not restored", NVS_NAMESPACE);
        return false;
    }
    const bool latched = prefs.getBool(NVS_KEY, false);
    prefs.end();
    return latched;
}

bool UncommandedHeatStore::save(bool latched) {
    Preferences prefs;
    if (!prefs.begin(NVS_NAMESPACE, false)) {
        ESP_LOGE(LOG_TAG, "Could not open NVS namespace %s", NVS_NAMESPACE);
        return false;
    }
    const bool saved = prefs.putBool(NVS_KEY, latched) > 0;
    prefs.end();
    if (!saved)
        ESP_LOGE(LOG_TAG, "Could not write the alarm state");
    return saved;
}

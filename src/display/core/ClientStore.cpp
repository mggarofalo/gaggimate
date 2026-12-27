#include "ClientStore.h"

#include <Preferences.h>
#include <esp_log.h>
#include <string>

static constexpr char LOG_TAG[] = "ClientStore";
static constexpr char NVS_NAMESPACE[] = "gm_clients";
// One string of hex (see ClientTable.h); a string because the simulator's Preferences has no putBytes.
static constexpr char NVS_KEY[] = "table";

client_table::Table ClientStore::load() {
    client_table::Table table;
    Preferences prefs;
    if (!prefs.begin(NVS_NAMESPACE, false)) {
        ESP_LOGE(LOG_TAG, "Could not open NVS namespace %s; starting with no paired clients", NVS_NAMESPACE);
        return table;
    }
    if (prefs.isKey(NVS_KEY) && !client_table::decode(prefs.getString(NVS_KEY, "").c_str(), table)) {
        ESP_LOGE(LOG_TAG, "Stored client table is unreadable; starting with no paired clients and pairing not required");
        table = client_table::Table{};
    }
    prefs.end();
    return table;
}

bool ClientStore::save(const client_table::Table &table) {
    Preferences prefs;
    if (!prefs.begin(NVS_NAMESPACE, false)) {
        ESP_LOGE(LOG_TAG, "Could not open NVS namespace %s", NVS_NAMESPACE);
        return false;
    }
    std::string stored = client_table::encode(table);
    const bool saved = prefs.putString(NVS_KEY, stored.c_str()) > 0;
    client_auth::wipe(&stored[0], stored.size()); // it holds every key
    prefs.end();
    if (!saved)
        ESP_LOGE(LOG_TAG, "Could not write the client table");
    return saved;
}

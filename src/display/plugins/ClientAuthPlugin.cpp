#include "ClientAuthPlugin.h"

#include <Arduino.h>
#include <display/core/Event.h>
#include <display/core/PluginManager.h>
#include <display/plugins/WebSocketHandler.h>
#include <esp_log.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <mbedtls/md.h>

ClientAuthPlugin ClientAuth;

using client_auth::Verdict;

static constexpr char LOG_TAG[] = "ClientAuth";
static constexpr int API_VERSION = 1; // "api" in /api/auth
// Request attributes that carry the verdict, and the slot of a signed request, from the first check to any later one.
static constexpr char VERDICT_ATTRIBUTE[] = "gm.auth";
static constexpr char SLOT_ATTRIBUTE[] = "gm.cid";
static constexpr uint16_t WS_POLICY_VIOLATION = 1008;

static void fillRandom(uint8_t *out, size_t len) {
    uint32_t word = 0;
    for (size_t i = 0; i < len; i++) {
        if (i % 4 == 0)
            word = esp_random(); // true random numbers only while Wi-Fi or Bluetooth is on (ESP-IDF, esp_random.h)
        out[i] = static_cast<uint8_t>(word >> (8 * (i % 4)));
    }
}

static client_auth::Digest hmacSha256(const uint8_t *key, size_t keyLen, const std::string &message) {
    client_auth::Digest digest{};
    if (mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), key, keyLen,
                        reinterpret_cast<const unsigned char *>(message.data()), message.size(), digest.data()) != 0) {
        ESP_LOGE(LOG_TAG, "HMAC failed");
        fillRandom(digest.data(), digest.size()); // a digest nobody can have guessed, so nothing matches it
    }
    return digest;
}

// Milliseconds since boot; 64 bits, so it does not wrap while a pairing window is open.
static uint64_t nowMs() { return static_cast<uint64_t>(esp_timer_get_time() / 1000); }

void ClientAuthPlugin::setup(Controller *, PluginManager *pluginManager) {
    {
        std::lock_guard<std::mutex> lock(mutex);
        table = store.load();
    }
    pluginManager->on("controller:wifi:connect", [this](Event const &event) { accessPoint = event.getInt("AP") != 0; });
    pluginManager->on("webui:ws:register", [this](Event const &event) { wsHandler = event.getPointer<WebSocketHandler>("ws"); });
    pluginManager->on("webui:server:register",
                      [this](Event const &event) { registerRoutes(event.getPointer<AsyncWebServer>("server")); });
}

void ClientAuthPlugin::registerRoutes(AsyncWebServer *server) {
    if (server == nullptr)
        return;
    {
        // The per-boot value is drawn here and not in setup(): this runs when Wi-Fi has connected or the access point
        // is up, before the server listens, and the generator needs the radio on. A value that repeated across boots
        // would let tokens from before a restart be replayed.
        std::lock_guard<std::mutex> lock(mutex);
        if (boot.empty()) {
            uint8_t bytes[8];
            fillRandom(bytes, sizeof(bytes));
            boot = client_auth::toHex(bytes, sizeof(bytes));
        }
    }
    server->on("/api/auth", HTTP_GET, [this](AsyncWebServerRequest *request) { handleAuth(request); });
    server->on("/api/pair", HTTP_ANY, [this](AsyncWebServerRequest *request) { handlePair(request); });
    // Added after WebUIPlugin's Origin check, so a request from another site's page is refused before its token is
    // looked at. Runs before every route, static file and the WebSocket upgrade; not calling next() ends the request.
    server->addMiddleware([this](AsyncWebServerRequest *request, ArMiddlewareNext next) {
        const Verdict verdict = verdictFor(request);
        if (!client_auth::isAllowed(verdict)) {
            ESP_LOGW(LOG_TAG, "Refused %s %s: %s", request->methodToString(), request->url().c_str(),
                     client_auth::reason(verdict));
            request->send(401, "text/plain", client_auth::reason(verdict));
            return;
        }
        next();
    });
}

bool ClientAuthPlugin::authorize(AsyncWebServerRequest *request) { return client_auth::isAllowed(verdictFor(request)); }

Verdict ClientAuthPlugin::verdictFor(AsyncWebServerRequest *request) {
    if (request->hasAttribute(VERDICT_ATTRIBUTE))
        return static_cast<Verdict>(request->getAttribute(VERDICT_ATTRIBUTE, 0L));

    client_auth::Request facts;
    facts.method = request->methodToString();
    facts.path = request->url().c_str();
    facts.hasHeader = request->hasHeader(client_auth::TOKEN_HEADER);
    if (facts.hasHeader)
        facts.header = request->header(client_auth::TOKEN_HEADER).c_str();
    facts.hasParam = request->hasArg(client_auth::TOKEN_PARAM);
    if (facts.hasParam)
        facts.param = request->arg(client_auth::TOKEN_PARAM).c_str();

    Verdict verdict;
    int signedBy = 0;
    {
        std::lock_guard<std::mutex> lock(mutex);
        verdict = client_auth::check(
            facts, mode(), boot,
            [this](int cid) -> const client_auth::Key * {
                const client_table::Client *client = table.find(cid);
                return client == nullptr ? nullptr : &client->key;
            },
            windows, hmacSha256, &signedBy);
        if (verdict == Verdict::Unsigned)
            unsignedRequests++;
    }
    request->setAttribute(VERDICT_ATTRIBUTE, static_cast<long>(verdict));
    request->setAttribute(SLOT_ATTRIBUTE, static_cast<long>(signedBy));
    return verdict;
}

bool ClientAuthPlugin::socketOpened(uint32_t id, AsyncWebServerRequest *upgrade) {
    int signedBy = 0;
    if (upgrade != nullptr) {
        verdictFor(upgrade); // already on the request from the middleware; this does not spend the counter again
        signedBy = static_cast<int>(upgrade->getAttribute(SLOT_ATTRIBUTE, 0L));
    }
    // Asked again under the lock: the switch or the client list may have changed since the upgrade was judged.
    std::lock_guard<std::mutex> lock(mutex);
    if (!client_auth::socketMayStay(signedBy, mode(), table.find(signedBy) != nullptr))
        return false;
    sockets[id] = signedBy;
    return true;
}

void ClientAuthPlugin::socketClosed(uint32_t id) {
    std::lock_guard<std::mutex> lock(mutex);
    sockets.erase(id);
}

bool ClientAuthPlugin::socketAllowed(uint32_t id) {
    std::lock_guard<std::mutex> lock(mutex);
    return sockets.count(id) > 0;
}

// After the switch or the client list changed. Sockets leave the list first, so their messages stop being handled at
// once; the close only asks the peer to go away.
void ClientAuthPlugin::closeSocketsThatMayNotStay() {
    std::vector<uint32_t> closing;
    {
        std::lock_guard<std::mutex> lock(mutex);
        for (auto it = sockets.begin(); it != sockets.end();) {
            if (client_auth::socketMayStay(it->second, mode(), table.find(it->second) != nullptr)) {
                ++it;
            } else {
                closing.push_back(it->first);
                it = sockets.erase(it);
            }
        }
    }
    for (const uint32_t id : closing) {
        ESP_LOGI(LOG_TAG, "Closing WebSocket %lu", static_cast<unsigned long>(id));
        if (wsHandler != nullptr)
            wsHandler->closeClient(id, WS_POLICY_VIOLATION, "unpaired");
    }
}

String ClientAuthPlugin::deviceId() {
    const uint64_t mac = ESP.getEfuseMac(); // the first octet of the address is the lowest byte
    char id[13];
    snprintf(id, sizeof(id), "%02x%02x%02x%02x%02x%02x", static_cast<unsigned>(mac & 0xff),
             static_cast<unsigned>(mac >> 8 & 0xff), static_cast<unsigned>(mac >> 16 & 0xff),
             static_cast<unsigned>(mac >> 24 & 0xff), static_cast<unsigned>(mac >> 32 & 0xff),
             static_cast<unsigned>(mac >> 40 & 0xff));
    return String(id);
}

// What a client needs before it can sign: who this is, whether signing is required, and the per-boot value.
void ClientAuthPlugin::handleAuth(AsyncWebServerRequest *request) {
    bool required;
    {
        std::lock_guard<std::mutex> lock(mutex);
        required = table.requirePairing;
    }
    AsyncResponseStream *response = request->beginResponseStream("application/json");
    response->addHeader("Cache-Control", "no-store");
    response->printf("{\"id\":\"%s\",\"api\":%d,\"auth\":%d,\"required\":%s,\"boot\":\"%s\"}", deviceId().c_str(), API_VERSION,
                     client_auth::SCHEME_VERSION, required ? "true" : "false", boot.c_str());
    request->send(response);
}

// A client redeems the code shown on the touch screen. Every refusal gets the same answer and leaves the window open.
// The client counts as paired only once it is stored: if that fails, the answer is 500 and the code can be used again.
void ClientAuthPlugin::handlePair(AsyncWebServerRequest *request) {
    if (request->method() != HTTP_POST) {
        request->send(405, "text/plain", "Method not allowed");
        return;
    }
    const std::string cid = request->arg("cid").c_str();
    const std::string name = request->arg("name").c_str();
    int slot = 0;
    bool stored = true;
    {
        std::lock_guard<std::mutex> lock(mutex);
        client_auth::Wiped<client_auth::Key> key;
        client_auth::Wiped<pairing_code::Window> before;
        before.value = pairing;
        if (pairing.redeem(cid, request->arg("cn").c_str(), name, request->arg("proof").c_str(), nowMs(), hmacSha256,
                           key.value)) {
            slot = atoi(cid.c_str());
            table.put(slot, name, key.value);
            stored = store.save(table);
            if (stored) {
                windows[slot - 1].clear();
            } else {
                table.remove(slot);
                pairing = before.value;
            }
        }
    }
    if (!stored) {
        ESP_LOGE(LOG_TAG, "Could not store client %d; not paired", slot);
        request->send(500, "text/plain", "Could not store the pairing");
        return;
    }
    if (slot == 0) {
        ESP_LOGW(LOG_TAG, "Refused a pairing request");
        request->send(403, "text/plain", "Pairing refused");
        return;
    }
    ESP_LOGI(LOG_TAG, "Paired client %d", slot);
    request->send(200, "application/json", String("{\"cid\":") + slot + "}");
}

PairingState ClientAuthPlugin::pairingState() {
    std::lock_guard<std::mutex> lock(mutex);
    const uint64_t now = nowMs();
    if (pairing.open && !pairing.isOpen(now))
        pairing.close(); // past its deadline: forget the code
    PairingState state;
    state.required = table.requirePairing;
    state.unsignedRequests = unsignedRequests;
    for (int cid = 1; cid <= client_auth::MAX_CLIENTS; cid++) {
        if (const client_table::Client *client = table.find(cid))
            state.clients.push_back({cid, client->name});
    }
    state.canPair = table.freeSlot() != 0;
    state.pairing = pairing.open;
    if (pairing.open) {
        state.pairingSerial = pairingSerial;
        state.pairingCid = pairing.cid;
        state.code = pairing.code;
        state.secondsLeft = pairing.secondsLeft(now);
    }
    return state;
}

bool ClientAuthPlugin::openPairing() {
    std::lock_guard<std::mutex> lock(mutex);
    const int slot = table.freeSlot();
    if (slot == 0)
        return false;
    client_auth::Wiped<pairing_code::Code> code;
    fillRandom(code.value.data(), code.value.size());
    pairing.start(slot, code.value, nowMs());
    pairingSerial++;
    return true;
}

void ClientAuthPlugin::cancelPairing() {
    std::lock_guard<std::mutex> lock(mutex);
    pairing.close();
}

// Revoke and the switch are stored before they count: a change that is lost at the next restart is worse than one that
// visibly did not happen. Both then close the WebSockets that may no longer stay.
bool ClientAuthPlugin::revokeClient(int cid) {
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (table.find(cid) == nullptr)
            return true;
        table.clients[cid - 1].used = false; // what is written leaves the record out
        if (!store.save(table)) {
            table.clients[cid - 1].used = true;
            return false;
        }
        table.remove(cid); // and now forget the key
        windows[cid - 1].clear();
        ESP_LOGI(LOG_TAG, "Revoked client %d", cid);
    }
    closeSocketsThatMayNotStay();
    return true;
}

bool ClientAuthPlugin::setRequirePairing(bool required) {
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (table.requirePairing == required)
            return true;
        table.requirePairing = required;
        if (!store.save(table)) {
            table.requirePairing = !required;
            return false;
        }
        ESP_LOGI(LOG_TAG, "Pairing is %s", required ? "required" : "not required");
    }
    closeSocketsThatMayNotStay();
    return true;
}
